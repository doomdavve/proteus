#include "core/boat_model.h"

#include "core/boat_raylib_bridge.h"

#include <math.h>
#include <string.h>

static const BoatColor glass = { 47, 110, 132, 255 };
static const BoatColor rubber = { 39, 48, 53, 255 };
static const BoatColor cream = { 232, 226, 202, 255 };
static const BoatColor steel = { 142, 158, 163, 255 };

BoatVec3 boat_model_rotation(BoatMat4 r)
{
    float y = asinf(Clamp(r.m8, -1, 1));
    if (fabsf(cosf(y)) < .0001f)
        return (BoatVec3) { atan2f(r.m6, r.m5), y, 0 };
    return (BoatVec3) { atan2f(-r.m9, r.m10), y, atan2f(-r.m4, r.m0) };
}

BoatVec3 boat_model_point(Transform3D pose, BoatVec3 local)
{
    return boat_vec3_add(pose.position,
        boat_vec3_transform(boat_vec3_mul(local, pose.scale), boat_mat4_rotate_xyz(pose.rotation)));
}

void boat_model_begin(BoatModel *m)
{
    m->mesh = (Mesh3D) { m->vertices, m->triangles, 0 };
    m->overflow = false;
}

static void triangle(BoatModel *m, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color)
{
    if (m->mesh.triangle_count == BOAT_MODEL_MAX_TRIANGLES) {
        m->overflow = true;
        return;
    }
    unsigned int i = (unsigned int)m->mesh.triangle_count * 3;
    m->vertices[i] = a;
    m->vertices[i + 1] = b;
    m->vertices[i + 2] = c;
    m->triangles[m->mesh.triangle_count++] = (Triangle3D) { { i, i + 1, i + 2 }, color };
}

static void quad(BoatModel *m, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatVec3 d, BoatColor color)
{
    triangle(m, a, b, c, color);
    triangle(m, a, c, d, color);
}

void boat_model_quad(BoatModel *m, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatVec3 d, BoatColor color)
{
    quad(m, a, b, c, d, color);
}

void boat_model_triangle(BoatModel *m, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color)
{
    triangle(m, a, b, c, color);
}

static void box_vertices(BoatModel *m, const BoatVec3 *v, BoatColor color)
{
    const int faces[][4] = { { 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 3, 7, 6, 2 },
        { 0, 4, 7, 3 }, { 1, 2, 6, 5 } };
    for (int i = 0; i < 6; ++i)
        quad(m, v[faces[i][0]], v[faces[i][1]], v[faces[i][2]], v[faces[i][3]], color);
}

void boat_model_box(BoatModel *m, BoatVec3 p, BoatVec3 size, BoatColor color)
{
    const BoatVec3 corners[] = { { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 },
        { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } };
    BoatVec3 v[8];
    for (int i = 0; i < 8; ++i)
        v[i] = boat_vec3_add(p, boat_vec3_scale(boat_vec3_mul(size, corners[i]), .5f));
    box_vertices(m, v, color);
}

void boat_model_beam(BoatModel *m, BoatVec3 a, BoatVec3 b, float width, BoatColor color)
{
    BoatVec3 along = boat_vec3_norm(boat_vec3_sub(b, a));
    BoatVec3 ref = fabsf(along.y) > .9f ? (BoatVec3) { 1, 0, 0 } : (BoatVec3) { 0, 1, 0 };
    BoatVec3 side = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(ref, along)), width * .5f);
    BoatVec3 up = boat_vec3_scale(boat_vec3_norm(boat_vec3_cross(along, side)), width * .5f);
    BoatVec3 v[8];
    for (int i = 0; i < 8; ++i) {
        int j = i % 4;
        v[i] = boat_vec3_add(i < 4 ? a : b,
            boat_vec3_add(boat_vec3_scale(side, j == 0 || j == 3 ? -1 : 1),
                boat_vec3_scale(up, j < 2 ? -1 : 1)));
    }
    box_vertices(m, v, color);
}

BoatModelSpec boat_model_preset(BoatModelKind kind)
{
    BoatModelSpec s = { .length = 4.5f,
        .beam = 1.9f,
        .draft = .35f,
        .freeboard = .65f,
        .bow_width = .10f,
        .stern_width = .85f,
        .windshield_rake = .35f,
        .hull = { 64, 124, 122, 255 },
        .deck = { 184, 147, 98, 255 },
        .trim = { 234, 222, 190, 255 } };
    switch (kind) {
    case BOAT_MODEL_RUNABOUT:
        s.length = 5.8f;
        s.beam = 2.15f;
        s.cabin_length = 1.3f;
        s.cabin_height = .55f;
        s.cabin_offset = -.5f;
        s.engines = 1;
        s.hull = (BoatColor) { 181, 66, 49, 255 };
        break;
    case BOAT_MODEL_CRUISER:
        s.length = 7.6f;
        s.beam = 2.8f;
        s.freeboard = .95f;
        s.cabin_length = 3.2f;
        s.cabin_height = 1.3f;
        s.cabin_offset = -.7f;
        s.engines = 1;
        s.hull = cream;
        s.trim = (BoatColor) { 42, 82, 113, 255 };
        break;
    case BOAT_MODEL_SAILBOAT:
        s.length = 8.4f;
        s.beam = 2.65f;
        s.draft = .8f;
        s.freeboard = .8f;
        s.stern_width = .6f;
        s.cabin_length = 2.8f;
        s.cabin_height = .65f;
        s.cabin_offset = -.3f;
        s.mast_height = 9;
        s.hull = (BoatColor) { 45, 72, 109, 255 };
        break;
    case BOAT_MODEL_WORKBOAT:
        s.length = 11;
        s.beam = 3.7f;
        s.draft = .85f;
        s.freeboard = 1.2f;
        s.bow_width = .32f;
        s.stern_width = 1;
        s.cabin_length = 3.6f;
        s.cabin_height = 1.9f;
        s.cabin_offset = -1.5f;
        s.windshield_rake = .10f;
        s.work_deck = true;
        s.hull = (BoatColor) { 43, 83, 90, 255 };
        s.trim = (BoatColor) { 222, 158, 58, 255 };
        break;
    case BOAT_MODEL_SPEEDBOAT:
        s.length = 8.1f;
        s.beam = 2.25f;
        s.freeboard = .6f;
        s.bow_width = .035f;
        s.cabin_length = 1.7f;
        s.cabin_height = .5f;
        s.cabin_offset = .1f;
        s.windshield_rake = .6f;
        s.engines = 2;
        s.hull = (BoatColor) { 225, 228, 221, 255 };
        s.trim = (BoatColor) { 203, 62, 40, 255 };
        break;
    case BOAT_MODEL_FERRY:
        s.length = 24;
        s.beam = 6.2f;
        s.draft = 1.2f;
        s.freeboard = 1.6f;
        s.bow_width = .25f;
        s.stern_width = .9f;
        s.cabin_length = 12;
        s.cabin_height = 2.4f;
        s.cabin_offset = -.6f;
        s.windshield_rake = .15f;
        s.passenger_deck = true;
        s.hull = (BoatColor) { 222, 220, 201, 255 };
        s.trim = (BoatColor) { 27, 85, 112, 255 };
        break;
    default:
        break;
    }
    return s;
}

static bool between(float value, float low, float high)
{
    return isfinite(value) && value >= low && value <= high;
}

bool boat_model_name_valid(const char name[BOAT_MODEL_NAME_BYTES])
{
    bool visible = false;
    for (unsigned i = 0; i < BOAT_MODEL_NAME_BYTES; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!c)
            return i == 0 || visible;
        bool letter = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!letter && c != ' ' && c != '.' && c != '-' && c != '\'')
            return false;
        visible |= letter;
    }
    return false;
}

bool boat_model_spec_valid(BoatModelSpec s)
{
    if (!between(s.length, 3, 40) || !between(s.beam, 1, 10) || !between(s.draft, .15f, 1.5f)
        || !between(s.freeboard, .35f, 3) || !between(s.bow_width, .02f, .45f)
        || !between(s.stern_width, .5f, 1) || !between(s.cabin_length, 0, s.length * .55f)
        || !between(s.cabin_height, 0, 2.5f)
        || !between(s.cabin_offset, -s.length * .2f, s.length * .2f)
        || !between(s.windshield_rake, 0, .6f) || !between(s.mast_height, 0, 12) || s.engines < 0
        || s.engines > 2
        || (s.cabin_height > 0
            && (s.cabin_length < .5f
                || s.cabin_length <= s.cabin_height * s.windshield_rake + .15f))
        || (s.mast_height > 0 && s.mast_height < s.freeboard + 2) || !boat_model_name_valid(s.name))
        return false;
    return true;
}

bool boat_model_spec_equal(const BoatModelSpec *a, const BoatModelSpec *b)
{
    return a->length == b->length && a->beam == b->beam && a->draft == b->draft
        && a->freeboard == b->freeboard && a->bow_width == b->bow_width
        && a->stern_width == b->stern_width && a->cabin_length == b->cabin_length
        && a->cabin_height == b->cabin_height && a->cabin_offset == b->cabin_offset
        && a->windshield_rake == b->windshield_rake && a->mast_height == b->mast_height
        && a->engines == b->engines && a->work_deck == b->work_deck && a->fenders == b->fenders
        && a->passenger_deck == b->passenger_deck && !memcmp(&a->hull, &b->hull, sizeof(BoatColor))
        && !memcmp(&a->deck, &b->deck, sizeof(BoatColor))
        && !memcmp(&a->trim, &b->trim, sizeof(BoatColor)) && !strcmp(a->name, b->name);
}

// Bundled 3x5 pixel capitals/digits. Every row has at most two runs, so 16 characters
// contribute at most 16 * 5 * 2 * 2 sides * 2 triangles = 640 triangles.
static const char *name_glyph(char c)
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-'";
    static const char *const rows[]
        = { "010101111101101", "110101110101110", "011100100100011", "110101101101110",
              "111100110100111", "111100110100100", "011100101101011", "101101111101101",
              "111010010010111", "001001001101010", "101101110101101", "100100100100111",
              "101111111101101", "101111111111101", "010101101101010", "110101110100100",
              "010101101111011", "110101110101101", "011100010001110", "111010010010010",
              "101101101101111", "101101101101010", "101101111111101", "101101010101101",
              "101101010010010", "111001010100111", "111101101101111", "010110010010111",
              "110001010100111", "110001010001110", "101101111001001", "111100110001110",
              "011100110101010", "111001010010010", "010101010101010", "010101011001110",
              "000000000000000", "000000000000010", "000000111000000", "010010000000000" };
    const char *found = strchr(alphabet, c);
    return found ? rows[found - alphabet] : rows[36];
}

// Intersection with the forward hull-side plane between the chine and trim rings.
// The generator scales X AND Z at the chine; applying only a constant beam offset would
// float letters away from the tapered hull. Four millimetres avoid coplanar depth fighting.
static BoatVec3 name_point(BoatModelSpec s, int side, float y, float z)
{
    float scale = .66f + .34f * (y + s.draft) / (.70f * s.freeboard + s.draft);
    float slope = s.beam * .10f / (s.length * .35f);
    return (BoatVec3) {
        side * (slope * z + (s.beam * .5f - slope * s.length * .05f) * scale + .004f), y, z
    };
}

static void name_panels(BoatModel *m, BoatModelSpec s, bool mirror)
{
    size_t length = strlen(s.name);
    if (!length)
        return;
    float columns = (float)(length * 4 - 1);
    float cell = fminf(s.length * .25f / columns, s.freeboard * .09f);
    float width = columns * cell, top = s.freeboard * .35f + cell * 2.5f;
    BoatColor ink = 299u * s.hull.r + 587u * s.hull.g + 114u * s.hull.b > 140000u
        ? (BoatColor) { 25, 31, 37, 255 }
        : (BoatColor) { 244, 240, 222, 255 };
    for (int side = -1; side <= 1; side += 2)
        for (size_t c = 0; c < length; ++c)
            for (int row = 0; row < 5; ++row) {
                const char *glyph = name_glyph(s.name[c]) + row * 3;
                for (int column = 0; column < 3;) {
                    if (glyph[column] != '1') {
                        ++column;
                        continue;
                    }
                    int start = column++;
                    while (column < 3 && glyph[column] == '1')
                        ++column;
                    float za
                        = -s.length * .09f + side * (width * .5f - ((float)c * 4 + start) * cell);
                    float zb
                        = -s.length * .09f + side * (width * .5f - ((float)c * 4 + column) * cell);
                    if (mirror) {
                        za = -s.length * .18f - za;
                        zb = -s.length * .18f - zb;
                    }
                    float ya = top - (row + 1) * cell, yb = top - row * cell;
                    BoatVec3 p0 = name_point(s, side, ya, za), p1 = name_point(s, side, ya, zb);
                    BoatVec3 p2 = name_point(s, side, yb, zb), p3 = name_point(s, side, yb, za);
                    if (mirror)
                        quad(m, p0, p3, p2, p1, ink);
                    else
                        quad(m, p0, p1, p2, p3, ink);
                }
            }
}

bool boat_model_generate(BoatModel *m, BoatModelSpec s)
{
    return boat_model_generate_oriented(m, s, false);
}

static bool generate(BoatModel *m, BoatModelSpec s, bool mirror_lettering, bool fishing)
{
    if (!m)
        return false;
    boat_model_begin(m);
    if (!boat_model_spec_valid(s))
        return false;
    float l = s.length, b = s.beam;
    BoatVec2 outline[] = { { -b * s.stern_width * .5f, l * .5f },
        { b * s.stern_width * .5f, l * .5f }, { b * .5f, l * .05f }, { b * .40f, -l * .30f },
        { b * s.bow_width * .5f, -l * .5f }, { -b * s.bow_width * .5f, -l * .5f },
        { -b * .40f, -l * .30f }, { -b * .5f, l * .05f } };
    // Chine, colored side, stripe, raised gunwale, inset cockpit edge, cockpit floor.
    float y[] = { -s.draft, s.freeboard * .70f, s.freeboard * .82f, s.freeboard, s.freeboard,
        s.freeboard * .62f };
    float scale[] = { .66f, 1, 1, 1, .86f, .86f };
    BoatColor colors[] = { s.hull, s.trim, s.hull, cream, s.deck };
    BoatVec3 rings[6][8];
    for (int r = 0; r < 6; ++r)
        for (int i = 0; i < 8; ++i)
            rings[r][i] = (BoatVec3) { outline[i].x * scale[r],
                y[r] + (fishing && r > 0 ? .32f * fmaxf(0, -outline[i].y / (l * .5f)) : 0),
                outline[i].y * scale[r] };
    for (int r = 0; r < 5; ++r)
        for (int i = 0; i < 8; ++i) {
            int j = (i + 1) % 8;
            quad(m, rings[r][i], rings[r][j], rings[r + 1][j], rings[r + 1][i], colors[r]);
        }
    for (int i = 0; i < 8; ++i) {
        triangle(m, (BoatVec3) { 0, y[5], 0 }, rings[5][i], rings[5][(i + 1) % 8], s.deck);
        triangle(m, (BoatVec3) { 0, y[0], 0 }, rings[0][(i + 1) % 8], rings[0][i], rubber);
    }
    float floor = y[5];
    // Broad foredeck, open rear cockpit, and seats keep the silhouettes readable at 320x200.
    boat_model_box(m, (BoatVec3) { 0, floor + .04f, -l * .27f },
        (BoatVec3) { b * .55f, .08f, l * .18f }, cream);
    for (int end = 0; end < 2; ++end)
        boat_model_box(m, (BoatVec3) { 0, floor + .22f, l * (.22f + end * .14f) },
            (BoatVec3) { b * .68f, .28f, .32f }, s.trim);
    if (s.cabin_height > 0) {
        float w = b * .67f, h = s.cabin_height, z = s.cabin_offset, d = s.cabin_length;
        float bottom = floor + .08f, top = bottom + h;
        BoatVec3 v[] = { { -w * .5f, bottom, z - d * .5f }, { w * .5f, bottom, z - d * .5f },
            { w * .45f, top, z - d * .5f + h * s.windshield_rake },
            { -w * .45f, top, z - d * .5f + h * s.windshield_rake },
            { -w * .5f, bottom, z + d * .5f }, { w * .5f, bottom, z + d * .5f },
            { w * .45f, top, z + d * .5f }, { -w * .45f, top, z + d * .5f } };
        box_vertices(m, v, cream);
        // Windows inset from the panel boundaries, offset outward to avoid coplanar faces.
        BoatVec3 front[4];
        for (int i = 0; i < 4; ++i) {
            BoatVec3 center = boat_vec3_scale(
                boat_vec3_add(boat_vec3_add(v[0], v[1]), boat_vec3_add(v[2], v[3])), .25f);
            front[i] = boat_vec3_lerp(center, v[i], .76f);
            front[i].z -= .015f;
        }
        quad(m, front[0], front[3], front[2], front[1], glass);
        for (int side = 0; side < 2; ++side) {
            const int ids[2][4] = { { 0, 4, 7, 3 }, { 5, 1, 2, 6 } };
            BoatVec3 pane[4], center = { 0 };
            for (int i = 0; i < 4; ++i)
                center = boat_vec3_add(center, boat_vec3_scale(v[ids[side][i]], .25f));
            for (int i = 0; i < 4; ++i) {
                pane[i] = boat_vec3_lerp(center, v[ids[side][i]], .73f);
                pane[i].x += side ? .015f : -.015f;
            }
            if (!s.passenger_deck) {
                quad(m, pane[0], pane[1], pane[2], pane[3], glass);
            } else {
                for (int window = 0; window < 8; ++window) {
                    float a = (window + .08f) / 8, b = (window + .92f) / 8;
                    quad(m, boat_vec3_lerp(pane[0], pane[1], a),
                        boat_vec3_lerp(pane[0], pane[1], b), boat_vec3_lerp(pane[3], pane[2], b),
                        boat_vec3_lerp(pane[3], pane[2], a), glass);
                }
            }
        }
        boat_model_box(m, (BoatVec3) { 0, top + .07f, z + h * s.windshield_rake * .25f },
            (BoatVec3) { w * 1.05f, .14f, d - h * s.windshield_rake * .5f + .12f }, s.trim);
    }
    if (s.passenger_deck) {
        float deck = floor + .08f + s.cabin_height + .14f;
        // Raised forward bridge, red funnel, open upper deck and chunky safety rails.
        boat_model_box(m, (BoatVec3) { 0, deck + .78f, -l * .15f },
            (BoatVec3) { b * .48f, 1.55f, l * .14f }, cream);
        boat_model_box(m, (BoatVec3) { 0, deck + .95f, -l * .221f },
            (BoatVec3) { b * .39f, .65f, .06f }, glass);
        for (int side = -1; side <= 1; side += 2) {
            boat_model_box(m, (BoatVec3) { side * b * .242f, deck + .95f, -l * .15f },
                (BoatVec3) { .06f, .65f, l * .11f }, glass);
            for (int post = 0; post < 7; ++post)
                boat_model_box(m,
                    (BoatVec3) { side * b * .31f, deck + .48f, -l * .22f + post * l * .075f },
                    (BoatVec3) { .09f, .96f, .09f }, cream);
            boat_model_box(m, (BoatVec3) { side * b * .31f, deck + .96f, l * .005f },
                (BoatVec3) { .10f, .10f, l * .46f }, cream);
        }
        boat_model_box(m, (BoatVec3) { 0, deck + 1.6f, -l * .15f },
            (BoatVec3) { b * .53f, .17f, l * .16f }, s.trim);
        boat_model_box(m, (BoatVec3) { 0, deck + .85f, l * .16f },
            (BoatVec3) { b * .22f, 1.7f, l * .08f }, (BoatColor) { 190, 66, 43, 255 });
        boat_model_box(m, (BoatVec3) { 0, deck + 1.72f, l * .16f },
            (BoatVec3) { b * .24f, .18f, l * .09f }, rubber);
        boat_model_box(
            m, (BoatVec3) { 0, deck + .22f, l * .05f }, (BoatVec3) { b * .4f, .44f, .5f }, s.trim);
    }
    for (int engine = 0; engine < s.engines; ++engine) {
        float x = s.engines == 1 ? 0 : (engine ? .25f : -.25f) * b;
        boat_model_box(m, (BoatVec3) { x, .05f, l * .51f }, (BoatVec3) { .23f, .65f, .21f }, steel);
        boat_model_box(m, (BoatVec3) { x, s.freeboard * .65f, l * .54f },
            (BoatVec3) { .42f, .52f, .5f }, rubber);
    }
    if (s.mast_height > 0) {
        BoatVec3 foot = { 0, floor, -l * .10f };
        BoatVec3 head = { 0, s.mast_height - (fishing ? .1f : 0), -l * .10f };
        boat_model_beam(m, foot, head, .13f, steel);
        boat_model_beam(m, (BoatVec3) { 0, floor + 1.2f, -l * .10f },
            (BoatVec3) { 0, floor + 1.2f, l * .30f }, .18f, cream);
        for (int side = -1; side <= 1; side += 2)
            boat_model_beam(
                m, head, (BoatVec3) { side * b * .4f, s.freeboard, l * .05f }, .035f, steel);
        boat_model_beam(m, head, (BoatVec3) { 0, s.freeboard, -l * .43f }, .035f, steel);
    }
    if (s.work_deck) {
        boat_model_box(
            m, (BoatVec3) { 0, floor + .45f, l * .25f }, (BoatVec3) { 1.3f, .9f, 1.1f }, s.trim);
        boat_model_beam(m, (BoatVec3) { -.9f, floor, l * .3f },
            (BoatVec3) { -.9f, floor + 2.5f, l * .3f }, .18f, s.trim);
        boat_model_beam(m, (BoatVec3) { -.9f, floor + 2.5f, l * .3f },
            (BoatVec3) { -.9f, floor + 2.5f, l * .04f }, .14f, s.trim);
        boat_model_beam(m, (BoatVec3) { -.9f, floor + 2.5f, l * .04f },
            (BoatVec3) { -.9f, floor + 1.5f, l * .04f }, .05f, rubber);
    }
    if (fishing) {
        // Clinker seams follow the hull facets instead of floating alongside a straight box.
        // A slight outward scale keeps them clear of the side faces in both renderers.
        for (int plank = 1; plank < 8; ++plank)
            for (int i = 0; i < 8; ++i) {
                int j = (i + 1) % 8;
                BoatVec3 panel[4];
                for (int v = 0; v < 4; ++v) {
                    int edge = v == 0 || v == 3 ? i : j;
                    float t = plank / 8.0f + (v >= 2 ? .018f : 0);
                    panel[v] = boat_vec3_lerp(rings[0][edge], rings[1][edge], t);
                    panel[v].x *= 1.004f;
                    panel[v].z *= 1.004f;
                }
                quad(m, panel[0], panel[1], panel[2], panel[3], s.trim);
            }
        boat_model_box(m, (BoatVec3) { -.55f, floor + .3f, -l * .05f }, (BoatVec3) { 1, .6f, 1.1f },
            (BoatColor) { 125, 98, 64, 255 });
        // Ensign on the aft wheelhouse; a two-sided cloth panel remains visible on either tack.
        float top = floor + .08f + s.cabin_height;
        BoatVec3 foot = { 0, top, s.cabin_offset + s.cabin_length * .3f };
        BoatVec3 head = boat_vec3_add(foot, (BoatVec3) { 0, 1.6f, 0 });
        boat_model_beam(m, foot, head, .055f, s.trim);
        for (int face = 0; face < 2; ++face)
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 3; ++col) {
                    const float xs[] = { 0, .28f, .41f, 1.1f };
                    const float ys[] = { 0, .23f, .35f, .65f };
                    BoatVec3 v[4] = { { xs[col], -ys[row], .03f }, { xs[col + 1], -ys[row], .03f },
                        { xs[col + 1], -ys[row + 1], .03f }, { xs[col], -ys[row + 1], .03f } };
                    for (int i = 0; i < 4; ++i)
                        v[i] = boat_vec3_add(head, v[i]);
                    BoatColor color = row == 1 || col == 1 ? (BoatColor) { 237, 193, 55, 255 }
                                                           : (BoatColor) { 44, 91, 148, 255 };
                    if (face)
                        quad(m, v[3], v[2], v[1], v[0], color);
                    else
                        quad(m, v[0], v[1], v[2], v[3], color);
                }
    }
    for (int side = -1; side <= 1; side += 2)
        for (int end = -1; end <= 1; end += 2) {
            float z = end * l * .24f;
            if (s.fenders && !fishing)
                boat_model_box(m, (BoatVec3) { side * b * .5f, s.freeboard * .48f, z },
                    (BoatVec3) { .22f, .55f, .25f }, cream);
            boat_model_box(m, (BoatVec3) { side * b * .39f, s.freeboard + .05f, z },
                (BoatVec3) { .23f, .10f, .12f }, steel);
        }
    if (fishing && s.fenders)
        for (int side = -1; side <= 1; side += 2)
            for (int fender = 0; fender < 6; ++fender) {
                float z = l * (-.27f + fender * .105f);
                float x = side * b
                    * (z < 0 ? .40f + .10f * (z / l + .30f) / .35f
                             : .5f - .15f * (z / l - .05f) / .45f);
                boat_model_beam(m, (BoatVec3) { x, s.freeboard + .12f, z },
                    (BoatVec3) { x + side * .16f, s.freeboard * .65f, z }, .035f, s.trim);
                boat_model_beam(m, (BoatVec3) { x + side * .16f, s.freeboard * .76f, z },
                    (BoatVec3) { x + side * .22f, s.freeboard * .15f, z + .14f }, .25f, rubber);
            }
    name_panels(m, s, mirror_lettering);
    if (m->overflow)
        m->mesh.triangle_count = 0;
    return !m->overflow;
}

bool boat_model_generate_oriented(BoatModel *m, BoatModelSpec s, bool mirror_lettering)
{
    return generate(m, s, mirror_lettering, false);
}

bool boat_model_generate_fishing(BoatModel *m, BoatModelSpec s)
{
    return generate(m, s, false, true);
}

void boat_model_vertical_bounds(BoatModelSpec spec, Transform3D pose, float *bottom, float *top)
{
    *bottom = INFINITY;
    *top = -INFINITY;
    float high = fmaxf(spec.mast_height, spec.freeboard + spec.cabin_height + .8f);
    for (int x = -1; x <= 1; x += 2)
        for (int z = -1; z <= 1; z += 2)
            for (int y = 0; y <= 1; ++y) {
                BoatVec3 point = boat_model_point(pose,
                    (BoatVec3) { x * (spec.beam * .5f + .3f), y ? high : -spec.draft - .2f,
                        z * (spec.length * .5f + .8f) });
                *bottom = fminf(*bottom, point.y);
                *top = fmaxf(*top, point.y);
            }
}
