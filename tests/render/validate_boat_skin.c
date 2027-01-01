#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "render/boat_cargo_view.h"
#include "render/boat_dinghy.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/boat_view.h"

// Keep the checks in Release builds, where CI runs this validator.
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Probe the flat rendered fabric, independently of its cell/triangle layout.
static BoatColor flag_color_at(const Mesh3D *mesh, float x, float y)
{
    for (size_t i = 0; i < mesh->triangle_count; ++i) {
        const Triangle3D *t = &mesh->triangles[i];
        BoatVec3 a = mesh->vertices[t->vertices[0]], b = mesh->vertices[t->vertices[1]],
                 c = mesh->vertices[t->vertices[2]];
        float area = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
        float u = ((b.y - c.y) * (x - c.x) + (c.x - b.x) * (y - c.y)) / area;
        float v = ((c.y - a.y) * (x - c.x) + (a.x - c.x) * (y - c.y)) / area;
        if (u >= 0 && v >= 0 && u + v <= 1)
            return t->color;
    }
    assert(!"Missing fabric at flag probe");
    return (BoatColor) { 0 };
}

static void flags(void)
{
    const float columns[] = { 0, .15625f, .3125f, .4375f, .55f, .6625f, .775f, .8875f, 1 };
    BoatFlagSurface surface;
    for (int y = 0; y < BOAT_FLAG_ROWS; ++y)
        for (int x = 0; x < BOAT_FLAG_COLS; ++x)
            surface.points[y * BOAT_FLAG_COLS + x] = (BoatVec3) { columns[x], y / 5.0f, 0 };
    BoatFlagSurface original = surface;
    BoatFlagMesh sweden_storage, other_storage;
    Mesh3D sweden = boat_flag_skin_mesh(&surface, BOAT_SKIN_SWEDEN, &sweden_storage);
    BoatFlagMesh retained = sweden_storage;
    const BoatColor fields[] = { { 0, 106, 167, 255 }, { 250, 246, 237, 255 }, { 198, 12, 48, 255 },
        { 186, 12, 47, 255 }, { 242, 118, 28, 255 }, { 0, 106, 167, 255 }, { 0, 106, 167, 255 } };
    const BoatColor crosses[] = { { 255, 205, 0, 255 }, { 0, 53, 128, 255 }, { 250, 246, 237, 255 },
        { 0, 32, 91, 255 }, { 58, 64, 70, 255 }, { 255, 205, 0, 255 }, { 255, 205, 0, 255 } };
    for (unsigned int skin = 0; skin < BOAT_SKIN_COUNT; ++skin) {
        Mesh3D mesh = boat_flag_skin_mesh(&surface, skin, &other_storage);
        assert(mesh.triangle_count == BOAT_FLAG_MESH_TRIANGLES);
        assert(memcmp(mesh.vertices, sweden.vertices, sizeof(other_storage.vertices)) == 0);
        for (size_t i = 0; i < mesh.triangle_count; ++i) {
            const Triangle3D *t = &mesh.triangles[i];
            for (int j = 0; j < 3; ++j)
                assert(t->vertices[j] < BOAT_FLAG_MESH_POINTS);
            assert(memcmp(t->vertices, sweden.triangles[i].vertices, sizeof(t->vertices)) == 0);
            assert(memcmp(&t->color, &mesh.triangles[(i / 4) * 4].color, sizeof(BoatColor)) == 0);
        }
        BoatColor field = flag_color_at(&mesh, .12f, .13f);
        BoatColor vertical = flag_color_at(&mesh, .375f, .13f);
        BoatColor horizontal = flag_color_at(&mesh, .12f, .51f);
        assert(memcmp(&field, &fields[skin], sizeof(BoatColor)) == 0);
        assert(memcmp(&vertical, &crosses[skin], sizeof(BoatColor)) == 0);
        assert(memcmp(&horizontal, &crosses[skin], sizeof(BoatColor)) == 0);
        if (skin == BOAT_SKIN_NORWAY) {
            BoatColor white = { 250, 246, 237, 255 };
            const BoatVec2 border[]
                = { { .33f, .13f }, { .42f, .13f }, { .12f, .42f }, { .12f, .58f } };
            for (size_t i = 0; i < sizeof(border) / sizeof(border[0]); ++i) {
                BoatColor color = flag_color_at(&mesh, border[i].x, border[i].y);
                assert(memcmp(&color, &white, sizeof(BoatColor)) == 0);
            }
        }
    }
    assert(memcmp(&surface, &original, sizeof(surface)) == 0);
    assert(memcmp(&sweden_storage, &retained, sizeof(retained)) == 0);
    boat_flag_skin_mesh(&surface, 999, &other_storage);
    assert(memcmp(&sweden_storage, &other_storage, sizeof(other_storage)) == 0);
}

static void twin_outboards(void)
{
    Boat boat
        = { .position = { 17, -8 }, .height = .3f, .heading = .7f, .roll = .12f, .pitch = -.2f };
    for (int steering = -1; steering <= 1; ++steering) {
        boat.engine_angle = steering * .6f;
        BoatPoseParts pose = boat_pose_parts(&boat);
        for (int side = -1; side <= 1; side += 2) {
            Transform3D motor = boat_skin_outboard_pose(pose.hull, pose.engine, side);
            BoatVec3 expected
                = boat_pose_attachment(&boat, (BoatVec3) { side * .36f, .4f, BOAT_ENGINE_ARM });
            assert(boat_vec3_dist(motor.position, expected) < .00001f);
            assert(boat_vec3_dist(motor.rotation, pose.engine.rotation) < .00001f);
            assert(boat_vec3_dist(motor.scale, pose.engine.scale) < .00001f);
        }
    }
}

static void cabin_waterline(void)
{
    BoatViewState view = { 0 };
    view.boat.heading = .7f;
    view.boat.roll = .2f;
    view.boat.pitch = -.12f;
    BoatFlag flag = { 0 };
    boat_flag_reset(&flag, boat_pose_hull(&view.boat), (BoatVec3) { 0 }, 0);
    BoatFlagSurface original = flag.surface;
    WaterfrontPlayerState normal = { 0 }, cabin = { 0 };
    view.skin = BOAT_SKIN_SWEDEN;
    boat_player_pose(&view, &flag, &normal);
    view.skin = BOAT_SKIN_CABIN;
    boat_player_pose(&view, &flag, &cabin);
    BoatVec3 offset
        = boat_vec3_transform((BoatVec3) { 0, -.40f, 0 }, boat_pose_rotation(&view.boat));
    assert(
        boat_vec3_dist(cabin.hull.position, boat_vec3_add(normal.hull.position, offset)) < .00001f);
    assert(boat_vec3_dist(cabin.cabin.position, boat_vec3_add(normal.cabin.position, offset))
        < .00001f);
    for (int i = 0; i < BOAT_FLAG_POINTS; ++i)
        assert(boat_vec3_dist(cabin.flag.points[i], boat_vec3_add(normal.flag.points[i], offset))
            < .00001f);
    assert(memcmp(&flag.surface, &original, sizeof(original)) == 0);
}

// Every aboard triangle follows the same hull transform. The skipper and motor also
// move locally on a turn, independently of the radio on the forward bench.
static void dinghy(void)
{
    static BoatModel still, turn, posed;
    Boat b = { 0 };
    boat_dinghy(&still, &b, 423);
    b.wheel = 1;
    b.engine_angle = .55f;
    boat_dinghy(&turn, &b, 423);
    b.heading = 2.4f;
    b.position = (BoatVec2) { 5170, -1850 };
    b.height = 1.4f;
    boat_dinghy(&posed, &b, 423);
    assert(!still.overflow && !turn.overflow && !posed.overflow);
    assert(still.mesh.triangle_count == turn.mesh.triangle_count
        && turn.mesh.triangle_count == posed.mesh.triangle_count);
    bool skipper = false, pip = false, engine = false;
    for (size_t i = 0; i < turn.mesh.triangle_count; ++i) {
        const BoatVec3 *v = &turn.vertices[3 * i];
        assert(boat_vec3_len(boat_vec3_cross(boat_vec3_sub(v[1], v[0]), boat_vec3_sub(v[2], v[0])))
            > .000001f);
        for (int j = 0; j < 3; j++) {
            size_t k = 3 * i + j;
            BoatVec3 p = turn.vertices[k];
            assert(boat_vec3_dist(boat_pose_attachment(&b, p), posed.vertices[k]) < .001f);
            float motion = boat_vec3_dist(still.vertices[k], p);
            if (p.z < -.5f && p.y > .7f) {
                pip = true;
                assert(motion == 0);
            }
            skipper |= p.z > .4f && p.y > 1.25f && motion > .05f;
            engine |= p.z > 1.65f && p.y < .8f && motion > .1f;
        }
    }
    assert(skipper && pip && engine);
}

static void fishing(void)
{
    static BoatModel local, posed;
    Boat b = { .wheel = .8f };
    boat_cargo_view_fishing(&local, &b, 23, false);
    assert(!local.overflow);
    size_t empty = local.mesh.triangle_count;
    boat_cargo_view_fishing(&local, &b, 23, true);
    b.heading = .9f;
    b.position = (BoatVec2) { 845, -518 };
    b.height = .7f;
    boat_cargo_view_fishing(&posed, &b, 23, true);
    assert(!local.overflow && !posed.overflow);
    assert(local.mesh.triangle_count > empty
        && local.mesh.triangle_count == posed.mesh.triangle_count);
    bool bow = false, stern = false;
    for (size_t i = 0; i < local.mesh.triangle_count; ++i) {
        const BoatVec3 *v = &local.vertices[3 * i];
        assert(boat_vec3_len(boat_vec3_cross(boat_vec3_sub(v[1], v[0]), boat_vec3_sub(v[2], v[0])))
            > .000001f);
        for (int j = 0; j < 3; ++j) {
            assert(
                boat_vec3_dist(boat_pose_attachment(&b, v[j]), posed.vertices[3 * i + j]) < .001f);
            bow |= v[j].z <= -2.75f && v[j].y > 1;
            stern |= v[j].z >= 2.75f && v[j].y < .8f;
            if (i >= empty)
                assert(v[j].z > 1.9f && v[j].y > .55f);
        }
    }
    assert(bow && stern);
}

// With the engine off, coasting faster than a following breeze reverses the cloth.
static void crew_flag(void)
{
    static BoatModel model;
    for (int fishing = 0; fishing < 2; ++fishing) {
        for (int moving = 0; moving < 2; ++moving) {
            Boat boat = { .velocity = { 0, moving ? -8 : 0 } };
            BoatFlag flag = { .breeze = { 0, 0, -4 } };
            for (int i = 0; i < 240; ++i) {
                boat.position.y += boat.velocity.y * BOAT_FLAG_STEP;
                boat_flag_step(
                    &flag, boat_pose_hull(&boat), boat_pose_velocity(&boat), i * BOAT_FLAG_STEP);
            }
            if (fishing)
                boat_cargo_view_fishing(&model, &boat, 2, true);
            else
                boat_cargo_view_dinghy(&model, &boat, 2, true);
            size_t first = model.mesh.triangle_count * 3;
            boat_crew_flag(&model, &boat, &flag.surface, fishing);
            assert(!model.overflow && model.mesh.triangle_count * 3 > first);
            BoatVec3 top
                = fishing ? (BoatVec3) { -.57f, 1.46f, 2.7f } : (BoatVec3) { -.49f, 1.18f, 1.52f };
            BoatVec3 pin = boat_pose_attachment(&boat, top);
            assert(boat_vec3_dist(model.vertices[first], pin) < .001f);
            float reach = 0;
            for (size_t i = first; i < model.mesh.triangle_count * 3; ++i)
                reach = fmaxf(reach, (moving ? 1 : -1) * (model.vertices[i].z - pin.z));
            assert(reach > .1f);
        }
    }
}

// Uncrewed HALV FEM has no skipper/Pip; moored transfer moves skipper + physical red-radio Pip
// from the old boat across the quay deck onto the new boat without overflowing BoatModel.
static void fishing_transfer(void)
{
    static BoatModel crewed, uncrewed, xfer_start, xfer_mid, xfer_end;
    const Boat b = { 0 };
    boat_fishing(&crewed, &b, 12);
    boat_model_begin(&uncrewed);
    boat_crew_hull_moored(&uncrewed, BOAT_CREW_HULL_FISHING, &(Boat) { 0 });
    assert(!uncrewed.overflow && uncrewed.mesh.triangle_count > 100);
    assert(uncrewed.mesh.triangle_count < crewed.mesh.triangle_count);
    for (size_t i = 0; i < uncrewed.mesh.triangle_count; ++i) {
        const BoatVec3 *v = &uncrewed.vertices[3 * i];
        assert(boat_vec3_len(boat_vec3_cross(boat_vec3_sub(v[1], v[0]), boat_vec3_sub(v[2], v[0])))
            > .000001f);
    }

    const BoatColor pip_red = { 176, 60, 50, 255 };
    const BoatColor oilskin_yellow = { 255, 201, 26, 255 };
    for (int reverse = 0; reverse < 2; ++reverse) {
        BoatTransferVisual tv = {
            .from_hull = reverse ? BOAT_CREW_HULL_FISHING : BOAT_CREW_HULL_DINGHY,
            .to_hull = reverse ? BOAT_CREW_HULL_DINGHY : BOAT_CREW_HULL_FISHING,
            .old_boat = { .position = { -16.0f, 54.5f }, .heading = 0.0f },
            .new_boat = { .position = { -16.0f, 49.5f }, .heading = 0.0f },
            .quay_wall = { -18.3f, 49.5f },
            .quay_outward = { 1.0f, 0.0f },
            .quay_deck_y = 1.6f,
        };
        tv.progress = 0.0f;
        boat_transfer_mesh(&xfer_start, &tv, 4.0, true);
        tv.progress = 0.5f;
        boat_transfer_mesh(&xfer_mid, &tv, 5.2, true);
        tv.progress = 1.0f;
        boat_transfer_mesh(&xfer_end, &tv, 6.4, true);
        assert(!xfer_start.overflow && !xfer_mid.overflow && !xfer_end.overflow);
        assert(xfer_start.mesh.triangle_count == xfer_mid.mesh.triangle_count
            && xfer_mid.mesh.triangle_count == xfer_end.mesh.triangle_count);

        // At midpoint, skipper (yellow oilskins) + physical red-radio Pip are up on the quay deck!
        bool skipper_on_quay = false, pip_on_quay = false;
        float mid_z_sum = 0, start_z_sum = 0, end_z_sum = 0;
        int yellow_cnt = 0;
        for (size_t i = 0; i < xfer_mid.mesh.triangle_count; ++i) {
            const BoatColor c = xfer_mid.triangles[i].color;
            const BoatVec3 p = xfer_mid.vertices[3 * i];
            if (!memcmp(&c, &oilskin_yellow, sizeof(c))) {
                skipper_on_quay |= (p.x > 18.5f && p.y >= 2.0f);
                start_z_sum += xfer_start.vertices[3 * i].z;
                mid_z_sum += p.z;
                end_z_sum += xfer_end.vertices[3 * i].z;
                ++yellow_cnt;
            }
            if (!memcmp(&c, &pip_red, sizeof(c)))
                pip_on_quay |= (p.x > 18.5f && p.y >= 2.2f);
        }
        assert(yellow_cnt > 20 && skipper_on_quay && pip_on_quay);
        // Skipper moves steadily from old boat Z (54.5) through mid (~52) to new boat Z (49.5).
        const float z0 = start_z_sum / yellow_cnt;
        const float z1 = mid_z_sum / yellow_cnt;
        const float z2 = end_z_sum / yellow_cnt;
        assert(z0 > z1 + 1.0f && z1 > z2 + 1.0f);

        // One boat outside the other: they step across and never touch the quay.
        tv.new_boat.position = (BoatVec2) { -13.5f, 54.5f };
        tv.progress = 0.5f;
        boat_transfer_mesh(&xfer_mid, &tv, 5.2, true);
        for (size_t i = 0; i < xfer_mid.mesh.triangle_count; ++i)
            assert(memcmp(&xfer_mid.triangles[i].color, &oilskin_yellow, sizeof(BoatColor))
                || xfer_mid.vertices[3 * i].x < 17.0f);
    }
}

int main(void)
{
    crew_flag();
    dinghy();
    fishing();
    fishing_transfer();
    cabin_waterline();
    twin_outboards();
    flags();
    // The countries share the white hull; the explorer's differs. Accent stripes retain a
    // distinct livery color.
    const BoatColor white_hull = { 239, 243, 245, 255 };
    for (unsigned int skin = 0; skin < BOAT_SKIN_CABIN; ++skin) {
        BoatSkinPalette palette = boat_skin_palette(skin);
        assert((memcmp(&palette.hull, &white_hull, sizeof(BoatColor)) == 0)
            == (skin < BOAT_SKIN_COUNTRIES));
        for (unsigned int other = 0; other < skin; ++other) {
            BoatSkinPalette previous = boat_skin_palette(other);
            assert(memcmp(&palette.accent, &previous.accent, sizeof(BoatColor)) != 0);
        }
    }
    // Every livery has identical vertices/topology. The broad color panels must differ.
    for (int part = BOAT_SKIN_HULL; part <= BOAT_SKIN_ENGINE; ++part) {
        const Mesh3D *base = boat_skin_mesh(0, part);
        assert(base && base->triangle_count > 0);
        for (unsigned int skin = 0; skin < BOAT_SKIN_CABIN; ++skin) {
            unsigned int parsed = 99;
            assert(boat_skin_parse(boat_skin_name(skin), &parsed) && parsed == skin);
            const Mesh3D *mesh = boat_skin_mesh(skin, part);
            assert(mesh->triangle_count == base->triangle_count);
            bool different = false;
            for (size_t i = 0; i < mesh->triangle_count; ++i) {
                const Triangle3D *t = &mesh->triangles[i];
                assert(memcmp(t->vertices, base->triangles[i].vertices, sizeof(t->vertices)) == 0);
                different |= memcmp(&t->color, &base->triangles[i].color, sizeof(BoatColor)) != 0;
                BoatVec3 v[3];
                for (int j = 0; j < 3; ++j) {
                    assert(t->vertices[j] < mesh->triangle_count * 3);
                    v[j] = mesh->vertices[t->vertices[j]];
                    assert(isfinite(v[j].x) && isfinite(v[j].y) && isfinite(v[j].z));
                    assert(memcmp(&v[j], &base->vertices[t->vertices[j]], sizeof(BoatVec3)) == 0);
                }
                assert(boat_vec3_len(
                           boat_vec3_cross(boat_vec3_sub(v[1], v[0]), boat_vec3_sub(v[2], v[0])))
                    > .000001f);
            }
            assert(skin == 0 || different);
        }
    }
    // GH3: the Grodan has its own hull and deck, no outboards, and flies a Swedish ensign from
    // its stern.
    unsigned int grodan = 99;
    assert(boat_skin_parse("grodan", &grodan) && grodan == BOAT_SKIN_GRODAN);
    assert(!boat_skin_outboards(grodan) && !boat_skin_outboards(BOAT_SKIN_CABIN));
    for (unsigned int skin = 0; skin < BOAT_SKIN_CABIN; ++skin)
        assert(boat_skin_outboards(skin));
    assert(boat_skin_mesh(grodan, BOAT_SKIN_HULL)->triangle_count > 0);
    assert(boat_skin_mesh(grodan, BOAT_SKIN_COCKPIT)->triangle_count > 0);
    unsigned int cabin = 99;
    assert(boat_skin_parse("cabin", &cabin) && cabin == BOAT_SKIN_CABIN);
    assert(boat_skin_mesh(cabin, BOAT_SKIN_HULL)->triangle_count > 0);
    assert(boat_skin_mesh(cabin, BOAT_SKIN_COCKPIT)->triangle_count > 0);
    for (int part = BOAT_SKIN_HULL; part <= BOAT_SKIN_COCKPIT; ++part) {
        const Mesh3D *mesh = boat_skin_mesh(cabin, part);
        for (size_t i = 0; i < mesh->triangle_count; ++i) {
            const Triangle3D *t = &mesh->triangles[i];
            BoatVec3 v[3];
            for (int j = 0; j < 3; ++j) {
                assert(t->vertices[j] < mesh->triangle_count * 3);
                v[j] = mesh->vertices[t->vertices[j]];
                assert(isfinite(v[j].x) && isfinite(v[j].y) && isfinite(v[j].z));
            }
            assert(
                boat_vec3_len(boat_vec3_cross(boat_vec3_sub(v[1], v[0]), boat_vec3_sub(v[2], v[0])))
                > .000001f);
        }
    }
    assert(boat_skin_mesh(999, BOAT_SKIN_HULL) == boat_skin_mesh(0, BOAT_SKIN_HULL));
    unsigned int unchanged = 2;
    assert(!boat_skin_parse("unknown", &unchanged) && unchanged == 2);
    assert(!boat_skin_parse(NULL, &unchanged));
    assert(!boat_skin_mesh(0, (BoatSkinPart)99));
    BoatModel custom;
    BoatSkinPalette palette = boat_skin_palette(0);
    palette.hull = (BoatColor) { 3, 7, 11, 255 };
    bool generated = boat_skin_generate(&custom, palette, BOAT_SKIN_HULL);
    assert(generated);
    bool found = false;
    for (size_t i = 0; i < custom.mesh.triangle_count; ++i)
        found |= memcmp(&custom.triangles[i].color, &palette.hull, sizeof(BoatColor)) == 0;
    assert(found);
    // World hull silhouette remains within the existing player footprint.
    Boat boat = { 0 };
    BoatPoseParts pose = boat_pose_parts(&boat);
    for (size_t i = 0; i < custom.mesh.triangle_count * 3; ++i) {
        BoatVec3 v = boat_model_point(pose.hull, custom.vertices[i]);
        assert(fabsf(v.x) <= 1.051f && v.z >= -2.311f && v.z <= 1.48f);
    }
    puts("Nordic skins and flags: independent colors, bordered cross, shared geometry, custom "
         "palette, finite nondegenerate meshes and bounds "
         "pass.");
    return 0;
}
