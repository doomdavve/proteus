#include "render/boat_dinghy.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"

#include <math.h>

static const BoatColor oak = { 172, 103, 53, 255 }, honey = { 224, 159, 87, 255 },
                       tar = { 77, 48, 37, 255 }, cream = { 250, 236, 196, 255 },
                       iron = { 58, 60, 68, 255 }, black = { 27, 35, 44, 255 },
                       oilskin = { 255, 201, 26, 255 }, ochre = { 212, 125, 12, 255 },
                       red = { 176, 60, 50, 255 };

static void box(BoatModel *m, float x, float y, float z, float w, float h, float d, BoatColor c)
{
    boat_model_box(m, (BoatVec3) { x, y, z }, (BoatVec3) { w, h, d }, c);
}

// Move a group of new triangles, e.g. the tiller and motor about their pintle.
static void pose(BoatModel *m, size_t first, BoatMat4 rotation, BoatVec3 at)
{
    for (size_t i = 3 * first; i < 3 * m->mesh.triangle_count; ++i)
        m->vertices[i] = boat_vec3_add(at, boat_vec3_transform(m->vertices[i], rotation));
}

// Tapered eight-sided shapes around Y. Widths and depths are radii.
static void taper(BoatModel *m, BoatVec3 base, BoatVec3 top, BoatColor color)
{
    static const BoatVec2 rim[] = { { 1, .41f }, { .41f, 1 }, { -.41f, 1 }, { -1, .41f },
        { -1, -.41f }, { -.41f, -1 }, { .41f, -1 }, { 1, -.41f } };
    BoatVec3 a[8], b[8];
    for (int i = 0; i < 8; ++i) {
        a[i] = (BoatVec3) { base.x * rim[i].x, base.y, base.z * rim[i].y };
        b[i] = (BoatVec3) { top.x * rim[i].x, top.y, top.z * rim[i].y };
    }
    for (int i = 0; i < 8; ++i) {
        int j = (i + 1) % 8;
        boat_model_quad(m, a[i], b[i], b[j], a[j], color);
        boat_model_triangle(m, b[i], (BoatVec3) { 0, top.y, 0 }, b[j], color);
        boat_model_triangle(m, a[j], (BoatVec3) { 0, base.y, 0 }, a[i], color);
    }
}

typedef struct {
    float z, beam, top;
} Station;

static void planking(BoatModel *m, const Station *station, size_t count, const BoatColor paint[5],
    BoatColor seam, bool patched)
{
    for (int side = -1; side <= 1; side += 2) {
        BoatVec3 prev[6];
        for (size_t i = 0; i < count; ++i) {
            float x = side * station[i].beam, z = station[i].z, y = station[i].top;
            BoatVec3 p[] = { { 0, -.26f, z }, { .69f * x, -.13f, z }, { .83f * x, .06f, z },
                { .93f * x, y - .21f, z }, { .98f * x, y - .075f, z }, { x, y, z } };
            if (i) {
                for (int j = 0; j < 5; ++j) {
                    BoatColor plank = paint[j];
                    if (patched && i == 5 && j == 3 && side == 1)
                        plank = oak; // One replacement plank, still unpainted.
                    int a = side > 0 ? j : j + 1, b = 2 * j + 1 - a;
                    boat_model_quad(m, prev[a], prev[b], p[b], p[a], plank);
                    boat_model_quad(m, p[a], p[b], prev[b], prev[a], j % 2 ? oak : tar);
                }
                boat_model_beam(m, prev[5], p[5], .065f, honey);
                boat_model_beam(m, prev[3], p[3], .02f, seam);
            }
            if (i == 0 || i + 1 == count) {
                for (int j = 0; j < 5; ++j) {
                    BoatVec3 a = { 0, p[j].y, z }, b = { 0, p[j + 1].y, z };
                    if (j) {
                        boat_model_triangle(m, a, p[j], p[j + 1], paint[j]);
                        boat_model_triangle(m, a, p[j + 1], p[j], paint[j]);
                    }
                    boat_model_triangle(m, a, p[j + 1], b, paint[j]);
                    boat_model_triangle(m, a, b, p[j + 1], paint[j]);
                }
            }
            for (int j = 0; j < 6; ++j)
                prev[j] = p[j];
        }
    }
}

static void hull(BoatModel *m)
{
    // Stem to transom, with the gunwales sweeping up at both ends.
    static const Station station[] = { { -1.60f, .05f, .63f }, { -1.33f, .38f, .54f },
        { -.96f, .59f, .46f }, { -.48f, .72f, .41f }, { .14f, .75f, .39f }, { .80f, .70f, .40f },
        { 1.30f, .61f, .43f }, { 1.60f, .54f, .45f } };
    static const BoatColor paint[] = { { 27, 55, 66, 255 }, { 31, 98, 122, 255 },
        { 44, 141, 156, 255 }, { 42, 116, 144, 255 }, { 250, 236, 196, 255 } };
    const BoatColor blue = { 37, 105, 127, 255 };
    planking(m, station, sizeof(station) / sizeof(*station), paint, blue, true);
    for (int side = -1; side <= 1; side += 2) {
        // Two oars stowed along the rails, leathers inside the rowlocks.
        float x = side * .56f;
        boat_model_beam(
            m, (BoatVec3) { x, .36f, -.89f }, (BoatVec3) { x, .37f, 1.14f }, .05f, honey);
        box(m, x, .365f, -.64f, .13f, .043f, .58f, oak);
        box(m, x, .365f, -.83f, .135f, .05f, .09f, cream);
        box(m, x, .37f, .13f, .066f, .064f, .21f, tar);
        box(m, x, .39f, .13f, .19f, .04f, .05f, iron);
    }
    // Raised floorboards clear the waterline in the open cockpit.
    for (int i = -3; i <= 3; ++i) {
        float length = (i == -3 || i == 3) ? 1.84f : 2.45f;
        box(m, .157f * i, .098f, .14f, .155f, .068f, length, i % 2 ? oak : honey);
    }
    box(m, 0, .45f, 1.57f, 1.1f, .07f, .10f, honey);
    box(m, 0, .31f, .90f, 1.24f, .09f, .33f, honey);
    box(m, 0, .36f, -.82f, 1.13f, .09f, .35f, honey);
    box(m, 0, .475f, -1.30f, .65f, .06f, .19f, oak);
    box(m, 0, .54f, -1.30f, .22f, .07f, .065f, iron);
    // Fuel tank and pail on opposite sides of the floor.
    box(m, -.31f, .25f, 1.26f, .34f, .27f, .41f, red);
    box(m, -.35f, .405f, 1.29f, .10f, .055f, .1f, black);
    box(m, -.23f, .39f, 1.26f, .035f, .055f, .43f, iron);
    size_t pail = m->mesh.triangle_count;
    taper(m, (BoatVec3) { .118f, -.03f, .118f }, (BoatVec3) { .163f, .25f, .163f }, cream);
    taper(m, (BoatVec3) { .146f, .25f, .146f }, (BoatVec3) { .146f, .26f, .146f }, iron);
    pose(m, pail, boat_mat4_identity(), (BoatVec3) { -.34f, .15f, -.26f });
}

static BoatVec3 outboard(BoatModel *m, float angle)
{
    const BoatVec3 pivot = { 0, .51f, 1.58f };
    BoatMat4 rotation = boat_mat4_rotate_y(-angle);
    size_t first = m->mesh.triangle_count;
    box(m, 0, -.32f, .21f, .14f, .91f, .20f, iron);
    box(m, 0, -.78f, .24f, .14f, .12f, .28f, black);
    box(m, 0, .05f, .2f, .37f, .26f, .43f, black);
    box(m, 0, .15f, .2f, .39f, .08f, .44f, red);
    box(m, 0, .235f, .2f, .37f, .095f, .42f, cream);
    box(m, 0, .295f, .25f, .16f, .035f, .09f, iron);
    box(m, 0, .05f, .42f, .17f, .07f, .02f, cream);
    const BoatVec3 grip = { -.11f, .12f, -.58f };
    boat_model_beam(m, (BoatVec3) { -.12f, 0, .11f }, grip, .06f, iron);
    box(m, grip.x, grip.y, grip.z, .087f, .09f, .19f, black);
    pose(m, first, rotation, pivot);
    return boat_vec3_add(pivot, boat_vec3_transform(grip, rotation));
}

static void arm(BoatModel *m, BoatVec3 shoulder, BoatVec3 hand, float side)
{
    BoatVec3 elbow = boat_vec3_lerp(shoulder, hand, .48f);
    elbow.x += side * .075f;
    elbow.z += .14f;
    boat_model_beam(m, shoulder, elbow, .16f, oilskin);
    boat_model_beam(m, elbow, hand, .135f, ochre);
    boat_model_box(m, hand, (BoatVec3) { .13f, .14f, .15f }, black);
}

static void skipper(BoatModel *m, const Boat *boat, BoatVec3 left, BoatVec3 right)
{
    const BoatColor navy = { 38, 54, 92, 255 }, skin = { 226, 176, 146, 255 };
    const BoatVec3 hip = { .235f, .43f, .88f };
    for (int side = -1; side <= 1; side += 2) {
        float x = hip.x + .128f * side;
        box(m, x, .438f, .67f, .18f, .17f, .51f, navy);
        box(m, x, .25f, .46f, .16f, .42f, .16f, navy);
        box(m, x, .22f, .45f, .18f, .18f, .19f, black);
        box(m, x, .18f, .37f, .18f, .10f, .34f, black);
    }
    // Lean into turns, counter the heel and brace on impact without lifting off the bench.
    float brace = boat_clamp(boat->wave_spray + boat->landing_time, 0, 1);
    float lean = boat_clamp(
        -.52f * sinf(boat->roll) - .055f * boat->roll_velocity + .15f * boat->wheel, -.38f, .38f);
    float bow = -.14f - .32f * brace - .24f * sinf(boat->pitch);
    BoatMat4 body = boat_mat4_mul(boat_mat4_rotate_x(bow), boat_mat4_rotate_z(lean));
    size_t first = m->mesh.triangle_count;
    taper(m, (BoatVec3) { .256f, 0, .20f }, (BoatVec3) { .227f, .53f, .16f }, oilskin);
    taper(m, (BoatVec3) { .262f, .33f, .203f }, (BoatVec3) { .24f, .43f, .19f }, ochre);
    taper(m, (BoatVec3) { .262f, .43f, .205f }, (BoatVec3) { .22f, .55f, .15f }, cream);
    box(m, 0, .56f, 0, .34f, .13f, .33f, navy);
    size_t head = m->mesh.triangle_count;
    box(m, 0, .17f, 0, .32f, .32f, .30f, skin);
    box(m, 0, .22f, .10f, .35f, .26f, .18f, tar);
    box(m, 0, .13f, -.17f, .086f, .08f, .065f, skin);
    for (int side = -1; side <= 1; side += 2)
        box(m, .085f * side, .19f, -.155f, .04f, .054f, .02f, black);
    // Sou'wester brim, band and crown.
    taper(m, (BoatVec3) { .30f, .244f, .30f }, (BoatVec3) { .223f, .325f, .22f }, oilskin);
    taper(m, (BoatVec3) { .223f, .325f, .22f }, (BoatVec3) { .215f, .365f, .21f }, ochre);
    taper(m, (BoatVec3) { .215f, .365f, .21f }, (BoatVec3) { .16f, .462f, .15f }, oilskin);
    pose(m, head, boat_mat4_rotate_y(.53f * boat->wheel), (BoatVec3) { 0, .556f, 0 });
    pose(m, first, body, hip);
    for (int side = -1; side <= 1; side += 2) {
        BoatVec3 shoulder
            = boat_vec3_add(hip, boat_vec3_transform((BoatVec3) { .225f * side, .46f, 0 }, body));
        arm(m, shoulder, side < 0 ? left : right, side);
    }
}

static void pip_chassis(BoatModel *m, float flex)
{
    // Pip is a portable red radio: cream speaker grille, yellow dial, carry handle and whip aerial.
    const BoatColor dial = { 255, 213, 89, 255 };
    box(m, 0, .221f, 0, .62f, .43f, .27f, red);
    box(m, .122f, .22f, .15f, .28f, .29f, .035f, cream);
    box(m, -.155f, .30f, .155f, .224f, .128f, .05f, dial);
    box(m, -.159f, .146f, .15f, .09f, .09f, .04f, black);
    box(m, 0, .526f, 0, .33f, .044f, .05f, iron);
    for (int side = -1; side <= 1; side += 2)
        box(m, side * .143f, .475f, 0, .045f, .105f, .05f, iron);
    BoatVec3 tip = { -.34f + boat_clamp(flex, -.22f, .22f), 1.04f, -.06f };
    boat_model_beam(m, (BoatVec3) { -.25f, .42f, 0 }, tip, .034f, iron);
    boat_model_box(m, tip, (BoatVec3) { .064f, .064f, .064f }, red);
}

static void pip(BoatModel *m, const Boat *boat, double time)
{
    // Pip is a portable radio. Face the loudspeaker and tuning dial towards the helm.
    box(m, -.25f, .46f, -.82f, .62f, .12f, .29f, tar);
    size_t first = m->mesh.triangle_count;
    float flex = .10f * sinf(boat_phase(9, time)) * boat->wave_spray + .08f * boat->roll_velocity;
    pip_chassis(m, flex);
    BoatMat4 tilt = boat_mat4_mul(boat_mat4_rotate_x(-.46f), boat_mat4_rotate_y(.13f));
    pose(m, first, tilt, (BoatVec3) { -.25f, .536f, -.78f });
}

static BoatVec3 hoist(bool fishing)
{
    return fishing ? (BoatVec3) { -.57f, 1.46f, 2.70f } : (BoatVec3) { -.49f, 1.18f, 1.52f };
}

static void staff(BoatModel *m, bool fishing)
{
    BoatVec3 top = hoist(fishing);
    box(m, top.x, top.y - .365f, top.z, .039f, .81f, .039f, oak);
    box(m, top.x, top.y + .05f, top.z, .066f, .064f, .066f, honey);
}

void boat_crew_flag(BoatModel *m, const Boat *boat, const BoatFlagSurface *cloth, bool fishing)
{
    // The presentation already integrates apparent wind and inertia in world space.
    // Re-pin each row to the smaller, vertical staff without rotating the wind with the hull.
    BoatFlagSurface small;
    for (int row = 0; row < BOAT_FLAG_ROWS; ++row) {
        BoatVec3 pin = hoist(fishing);
        pin.y -= .315f * row / (BOAT_FLAG_ROWS - 1);
        pin = boat_pose_attachment(boat, pin);
        int root = row * BOAT_FLAG_COLS;
        for (int i = root; i < root + BOAT_FLAG_COLS; ++i) {
            BoatVec3 offset = boat_vec3_sub(cloth->points[i], cloth->points[root]);
            small.points[i] = boat_vec3_add(pin, boat_vec3_scale(offset, .5f / BOAT_FLAG_WIDTH));
        }
    }
    Mesh3D mesh = boat_flag_mesh(&small);
    for (size_t i = 0; i < mesh.triangle_count; ++i) {
        const Triangle3D *t = &mesh.triangles[i];
        boat_model_triangle(m, mesh.vertices[t->vertices[0]], mesh.vertices[t->vertices[1]],
            mesh.vertices[t->vertices[2]], t->color);
    }
}

void boat_dinghy(BoatModel *m, const Boat *boat, double time)
{
    boat_model_begin(m);
    hull(m);
    skipper(m, boat, outboard(m, boat->engine_angle), (BoatVec3) { .62f, .485f, .60f });
    pip(m, boat, time);
    staff(m, false);
    pose(m, 0, boat_pose_rotation(boat),
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y });
}

// A low, open-backed canvas hood stretched across two curved hoops.
static void shelter(BoatModel *m)
{
    const BoatColor canvas = { 39, 133, 122, 255 };
    for (int side = -1; side <= 1; side += 2) {
        BoatVec3 front[] = { { .75f * side, .86f, -1.84f }, { .53f * side, 1.12f, -1.61f },
            { 0, 1.2f, -1.61f } };
        BoatVec3 rear[]
            = { { 1.01f * side, .66f, -.65f }, { .78f * side, 1.21f, -.65f }, { 0, 1.34f, -.65f } };
        for (int i = 0; i < 2; ++i) {
            boat_model_quad(m, front[i], front[i + 1], rear[i + 1], rear[i], canvas);
            boat_model_quad(m, front[i], rear[i], rear[i + 1], front[i + 1], canvas);
            boat_model_beam(m, rear[i], rear[i + 1], .05f, cream);
            boat_model_beam(m, front[i], front[i + 1], .04f, cream);
        }
        BoatVec3 foot = { 0, .86f, -1.84f };
        boat_model_quad(m, foot, front[0], front[1], front[2], canvas);
        boat_model_quad(m, foot, front[2], front[1], front[0], canvas);
    }
}

static void helm_console(BoatModel *m, float wheel, BoatVec3 *left_grip, BoatVec3 *right_grip)
{
    box(m, .235f, .46f, .1f, .45f, .70f, .31f, oak);
    box(m, .235f, .76f, .31f, .10f, .10f, .26f, iron);
    const BoatVec3 hub = { .235f, .76f, .43f };
    BoatMat4 turn = boat_mat4_rotate_z(-.65f * wheel);
    size_t first = m->mesh.triangle_count;
    BoatVec3 rim[] = { { .21f, 0, 0 }, { .15f, .15f, 0 }, { 0, .21f, 0 }, { -.15f, .15f, 0 },
        { -.21f, 0, 0 }, { -.15f, -.15f, 0 }, { 0, -.21f, 0 }, { .15f, -.15f, 0 } };
    for (int i = 0; i < 8; ++i) {
        boat_model_beam(m, rim[i], rim[(i + 1) % 8], .045f, tar);
        if (i % 2 == 0)
            boat_model_beam(m, (BoatVec3) { 0 }, rim[i], .035f, iron);
    }
    pose(m, first, turn, hub);
    if (left_grip)
        *left_grip = boat_vec3_add(hub, boat_vec3_transform(rim[4], turn));
    if (right_grip)
        *right_grip = boat_vec3_add(hub, boat_vec3_transform(rim[0], turn));
}

static void fishing_hull_body(BoatModel *m, bool compact)
{
    static const Station station[] = { { -2.75f, .055f, 1.16f }, { -2.42f, .42f, 1.02f },
        { -1.84f, .75f, .86f }, { -.65f, 1.01f, .66f }, { .22f, 1.05f, .61f }, { 1.36f, 1, .59f },
        { 2.28f, .88f, .63f }, { 2.75f, .76f, .69f } };
    static const BoatColor paint[] = { { 60, 42, 35, 255 }, { 133, 61, 34, 255 },
        { 186, 94, 43, 255 }, { 223, 146, 70, 255 }, { 250, 236, 196, 255 } };
    planking(m, station, sizeof(station) / sizeof(*station), paint, tar, false);
    shelter(m);
    for (int i = -4; i <= 4; ++i)
        box(m, .17f * i, .095f, .48f, .168f, .07f, (i == -4 || i == 4) ? 2.86f : 3.75f,
            i % 2 ? honey : oak);
    box(m, 0, .31f, .90f, 1.84f, .09f, .33f, honey);
    box(m, 0, .36f, 2.26f, 1.43f, .46f, .72f, oak);
    box(m, 0, .555f, 2.26f, 1.46f, .07f, .74f, honey);
    box(m, 0, .69f, 2.73f, 1.53f, .08f, .12f, honey);
    // Red and white net floats hung from the gunwales.
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 3; ++i) {
            float z = .57f + .36f * i;
            BoatVec3 at = { side * 1.115f, .34f, z };
            boat_model_beam(m, at, (BoatVec3) { side * 1.01f, .62f, z }, .035f, tar);
            if (compact) {
                box(m, at.x, at.y - .07f, at.z, .22f, .14f, .22f, cream);
                box(m, at.x, at.y + .07f, at.z, .20f, .14f, .20f, red);
            } else {
                size_t first = m->mesh.triangle_count;
                taper(m, (BoatVec3) { .08f, -.15f, .08f }, (BoatVec3) { .145f, 0, .145f }, cream);
                taper(m, (BoatVec3) { .145f, 0, .145f }, (BoatVec3) { .075f, .15f, .075f }, red);
                pose(m, first, boat_mat4_identity(), at);
            }
        }
    }
}

void boat_fishing(BoatModel *m, const Boat *boat, double time)
{
    boat_model_begin(m);
    fishing_hull_body(m, false);
    BoatVec3 left = { 0 }, right = { 0 };
    helm_console(m, boat->wheel, &left, &right);
    skipper(m, boat, left, right);
    box(m, -.42f, .385f, -.11f, .67f, .51f, .36f, oak);
    size_t radio = m->mesh.triangle_count;
    pip(m, boat, time);
    pose(m, radio, boat_mat4_identity(), (BoatVec3) { -.17f, .24f, .71f });
    staff(m, true);
    pose(m, 0, boat_pose_rotation(boat),
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y });
}

void boat_crew_cockpit(BoatModel *m, const Boat *boat, double time, const BoatModelSpec *spec)
{
    if (spec->cabin_height > 1)
        return;
    // The first seat of boat_model_generate() is where they sit.
    const float floor = .62f * spec->freeboard, seat = .22f * spec->length;
    const size_t first = m->mesh.triangle_count;
    BoatVec3 left = { 0 }, right = { 0 };
    helm_console(m, boat->wheel, &left, &right);
    skipper(m, boat, left, right);
    pose(m, first, boat_mat4_identity(), (BoatVec3) { .06f, floor - .13f, seat - .96f });
    const size_t radio = m->mesh.triangle_count;
    pip(m, boat, time);
    pose(m, radio, boat_mat4_identity(), (BoatVec3) { -.17f, floor - .17f, seat + .78f });
    pose(m, first, boat_pose_rotation(boat),
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y });
}

static void append_parcel(BoatModel *m, const Boat *boat, BoatVec3 at, float size)
{
    const BoatColor paper = { 205, 152, 86, 255 }, string = { 112, 72, 38, 255 };
    size_t first = m->mesh.triangle_count;
    box(m, at.x, at.y, at.z, .62f * size, .44f * size, .52f * size, paper);
    box(m, at.x, at.y, at.z, .64f * size, .46f * size, .07f * size, string);
    box(m, at.x, at.y, at.z, .07f * size, .46f * size, .54f * size, string);
    pose(m, first, boat_pose_rotation(boat),
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y });
}

static void append_uncrewed_hull(
    BoatModel *m, BoatCrewHull kind, const Boat *boat, bool parcel, bool compact)
{
    if (kind == BOAT_CREW_HULL_NONE)
        return;
    size_t first = m->mesh.triangle_count;
    if (kind == BOAT_CREW_HULL_FISHING) {
        fishing_hull_body(m, compact);
        helm_console(m, boat->wheel, NULL, NULL);
        box(m, -.42f, .385f, -.11f, .67f, .51f, .36f, oak);
        staff(m, true);
    } else {
        hull(m);
        outboard(m, boat->engine_angle);
        staff(m, false);
    }
    pose(m, first, boat_pose_rotation(boat),
        (BoatVec3) { -boat->position.x, boat->height, boat->position.y });
    if (parcel) {
        if (kind == BOAT_CREW_HULL_FISHING)
            append_parcel(m, boat, (BoatVec3) { .34f, .81f, 2.26f }, 1.0f);
        else
            append_parcel(m, boat, (BoatVec3) { .29f, .53f, -.82f }, .56f);
    }
}

static float smoothstep01(float t)
{
    float u = boat_clamp(t, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

// Standing/walking skipper in yellow oilskins and sou'wester, carrying physical red-radio Pip.
// Built in local space facing +Z with feet at Y=0, then scaled and posed onto the quay/gunwale.
static void append_transfer_crew(
    BoatModel *m, BoatVec3 feet, float heading, float stride, float bob, double time)
{
    const BoatColor navy = { 38, 54, 92, 255 }, skin = { 226, 176, 146, 255 };
    const size_t first = m->mesh.triangle_count;

    // Legs and black sea boots with walking stride.
    for (int side = -1; side <= 1; side += 2) {
        const size_t leg = m->mesh.triangle_count;
        const float swing = (float)side * stride;
        box(m, 0, -.26f, 0, .17f, .52f, .18f, navy);
        box(m, 0, -.54f, .02f, .19f, .24f, .22f, black);
        box(m, 0, -.64f, .07f, .19f, .10f, .32f, black);
        pose(m, leg, boat_mat4_rotate_x(swing), (BoatVec3) { .13f * side, .68f, 0 });
    }

    // Yellow oilskin coat with ochre/cream bands and navy collar (crisp boxes match quay cast).
    const size_t body = m->mesh.triangle_count;
    box(m, 0, .20f, 0, .50f, .40f, .36f, oilskin);
    box(m, 0, .43f, 0, .52f, .10f, .38f, ochre);
    box(m, 0, .52f, 0, .48f, .10f, .34f, cream);
    box(m, 0, .61f, 0, .34f, .12f, .32f, navy);
    // Head and yellow sou'wester facing +Z.
    const size_t head = m->mesh.triangle_count;
    box(m, 0, .17f, 0, .32f, .32f, .30f, skin);
    box(m, 0, .22f, -.10f, .35f, .26f, .18f, tar);
    box(m, 0, .13f, .17f, .086f, .08f, .065f, skin);
    for (int side = -1; side <= 1; side += 2)
        box(m, .085f * side, .19f, .155f, .04f, .054f, .02f, black);
    box(m, 0, .29f, -.03f, .54f, .07f, .54f, oilskin);
    box(m, 0, .35f, -.01f, .40f, .06f, .40f, ochre);
    box(m, 0, .42f, 0, .34f, .12f, .34f, oilskin);
    pose(m, head, boat_mat4_identity(), (BoatVec3) { 0, .59f, 0 });
    pose(m, body, boat_mat4_identity(), (BoatVec3) { 0, .68f, 0 });

    // Both arms reaching forward to hold physical red-radio Pip at chest height.
    for (int side = -1; side <= 1; side += 2) {
        const BoatVec3 shoulder = { .24f * side, 1.15f, .02f };
        const BoatVec3 elbow = { .29f * side, .92f, .18f };
        const BoatVec3 hand = { .23f * side, .95f, .40f };
        boat_model_beam(m, shoulder, elbow, .15f, oilskin);
        boat_model_beam(m, elbow, hand, .13f, ochre);
        boat_model_box(m, hand, (BoatVec3) { .12f, .13f, .14f }, black);
    }

    // Physical red portable radio Pip held squarely in front of the skipper.
    const size_t radio = m->mesh.triangle_count;
    const float flex = .07f * sinf(boat_phase(8, time) + stride * 4.0f);
    pip_chassis(m, flex);
    for (size_t i = 3 * radio; i < 3 * m->mesh.triangle_count; ++i)
        m->vertices[i] = boat_vec3_scale(m->vertices[i], .82f);
    pose(m, radio, boat_mat4_rotate_x(-.14f), (BoatVec3) { 0, .82f, .42f });

    // Match the slightly taller quay-scale silhouette of village characters so skipper + Pip read
    // clearly at 320x200 beside the boats and Tore.
    const float scale = 1.24f;
    for (size_t i = 3 * first; i < 3 * m->mesh.triangle_count; ++i)
        m->vertices[i] = boat_vec3_scale(m->vertices[i], scale);
    pose(m, first, boat_mat4_rotate_y(heading), (BoatVec3) { feet.x, feet.y + bob, feet.z });
}

void boat_crew_hull_moored(BoatModel *model, BoatCrewHull hull, const Boat *boat)
{
    append_uncrewed_hull(model, hull, boat, false, true);
}

static float along_quay(const BoatTransferVisual *t, BoatVec2 position)
{
    const BoatVec2 tangent = { -t->quay_outward.y, t->quay_outward.x };
    return boat_vec2_dot(boat_vec2_sub(position, t->quay_wall), tangent);
}

static BoatVec3 quay_deck_beside(const BoatTransferVisual *t, BoatVec2 boat_pos)
{
    const BoatVec2 wall = t->quay_wall, outward = t->quay_outward;
    const BoatVec2 tangent = { -outward.y, outward.x };
    const float deck_y = t->quay_deck_y;
    float along = along_quay(t, boat_pos);
    if (t->quay_half_length > 0) // A long boat may reach past the end of the deck.
        along = boat_clamp(along, -t->quay_half_length, t->quay_half_length);
    const BoatVec2 on_deck = boat_vec2_sub(
        boat_vec2_add(wall, boat_vec2_scale(tangent, along)), boat_vec2_scale(outward, 0.92f));
    return (BoatVec3) { -on_deck.x, deck_y, on_deck.y };
}

void boat_transfer_mesh(
    BoatModel *model, const BoatTransferVisual *transfer, double time, bool reset)
{
    if (reset)
        boat_model_begin(model);
    if (!transfer)
        return;
    const bool compact
        = transfer->from_hull != BOAT_CREW_HULL_NONE && transfer->to_hull != BOAT_CREW_HULL_NONE;
    append_uncrewed_hull(model, transfer->to_hull, &transfer->new_boat, transfer->parcel, compact);
    append_uncrewed_hull(model, transfer->from_hull, &transfer->old_boat, false, compact);

    const BoatVec3 old_cockpit
        = boat_pose_attachment(&transfer->old_boat, (BoatVec3) { .15f, .24f, .55f });
    const BoatVec3 new_cockpit
        = boat_pose_attachment(&transfer->new_boat, (BoatVec3) { .15f, .24f, .55f });
    const BoatVec3 quay_from = quay_deck_beside(transfer, transfer->old_boat.position);
    const BoatVec3 quay_to = quay_deck_beside(transfer, transfer->new_boat.position);
    const bool across = fabsf(along_quay(transfer, transfer->old_boat.position)
                            - along_quay(transfer, transfer->new_boat.position))
        < 1;

    const float u = boat_clamp(transfer->progress, 0.0f, 1.0f);
    BoatVec3 feet = quay_from;
    BoatVec3 dir = boat_vec3_sub(quay_to, quay_from);
    float stride = 0.0f, bob = 0.0f;
    if (across) { // Over the two gunwales.
        const float p = smoothstep01(u);
        feet = boat_vec3_lerp(old_cockpit, new_cockpit, p);
        feet.y += .55f * sinf(BOAT_PI * p);
        dir = boat_vec3_sub(new_cockpit, old_cockpit);
        stride = .3f * sinf(p * BOAT_PI * 4.0f);
    } else if (u < .24f) {
        const float p = smoothstep01(u / .24f);
        feet = boat_vec3_lerp(old_cockpit, quay_from, p);
        feet.y += .26f * sinf(BOAT_PI * p);
        dir = boat_vec3_sub(quay_from, old_cockpit);
        stride = .28f * sinf(p * BOAT_PI * 2.0f);
    } else if (u <= .76f) {
        const float p = smoothstep01((u - .24f) / .52f);
        feet = boat_vec3_lerp(quay_from, quay_to, p);
        dir = boat_vec3_sub(quay_to, quay_from);
        if (hypotf(dir.x, dir.z) < .1f)
            dir = boat_vec3_sub(new_cockpit, quay_to);
        stride = .38f * sinf(p * BOAT_PI * 6.0f);
        bob = .06f * fabsf(sinf(p * BOAT_PI * 6.0f));
    } else {
        const float p = smoothstep01((u - .76f) / .24f);
        feet = boat_vec3_lerp(quay_to, new_cockpit, p);
        feet.y += .22f * sinf(BOAT_PI * p);
        dir = boat_vec3_sub(new_cockpit, quay_to);
        stride = .25f * sinf(p * BOAT_PI * 2.0f);
    }
    const float heading
        = hypotf(dir.x, dir.z) > .01f ? atan2f(dir.x, dir.z) : transfer->new_boat.heading;
    append_transfer_crew(model, feet, heading, stride, bob, time);
}
