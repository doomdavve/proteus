// Deterministic banking presentation audit, sharing free-drive inputs with the dynamics validator.
#include "core/boat_math.h"
#include "platform/boat_file.h"
#include "platform/boat_image.h"
#include "render/boat_view.h"
#include "scenery/boat_scenery.h"
#include "support/boat_banking_fixture.h"
#include "support/boat_test_session.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fprintf(stderr, "Banking review line %d: %s\n", __LINE__, #c);                         \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static void load_scenery(void)
{
    if (boat_scenery_load_all("assets/")
        && boat_scenery_load_location(&test_river_definition, "assets/"))
        return;
    if (!boat_scenery_load_all(PROTEUS_SOURCE_DIR "/assets/")
        || !boat_scenery_load_location(&test_river_definition, PROTEUS_SOURCE_DIR "/assets/")) {
        fprintf(stderr,
            "Cannot load the scenery packs from " PROTEUS_SOURCE_DIR "/assets/geometry/.\n");
        exit(1);
    }
}

// Independent elementary rotations: roll in hull space, pitch, then world heading.
static BoatVec3 rotate(BoatVec3 p, const Boat *b)
{
    float c = cosf(b->roll), s = sinf(b->roll);
    p = (BoatVec3) { c * p.x - s * p.y, s * p.x + c * p.y, p.z };
    c = cosf(b->pitch);
    s = sinf(b->pitch);
    p = (BoatVec3) { p.x, c * p.y - s * p.z, s * p.y + c * p.z };
    c = cosf(b->heading);
    s = sinf(b->heading);
    return (BoatVec3) { c * p.x + s * p.z, p.y, -s * p.x + c * p.z };
}

static BoatVec3 point(Transform3D t, BoatVec3 p)
{
    return boat_vec3_add(t.position,
        boat_vec3_transform(boat_vec3_mul(p, t.scale), boat_mat4_rotate_xyz(t.rotation)));
}

static int pose_check(const BoatSession *session)
{
    const Boat *b = &session->boat;
    const BoatPresentation *view = &session->presentation;
    WaterfrontPlayerState p = { 0 };
    boat_player_pose(SESSION_VIEW(session), &view->flag, &p);
    BoatVec3 base = { -b->position.x, b->height, b->position.y };
    const BoatVec3 probes[] = { { 0, 0, 0 }, { 1, .3f, -.7f }, { -.8f, 1, 1 } };
    for (int i = 0; i < 3; ++i) {
        BoatVec3 q = probes[i];
        float error = boat_vec3_dist(
            point(p.hull, q), boat_vec3_add(base, rotate(boat_vec3_scale(q, 1.4f), b)));
        CHECK(error < .00003f);
        BoatVec3 cabin
            = boat_vec3_add(boat_vec3_mul(q, (BoatVec3) { 1, .7f, 1 }), (BoatVec3) { 0, 1.1f, 0 });
        CHECK(boat_vec3_dist(point(p.cabin, q), boat_vec3_add(base, rotate(cabin, b))) < .00003f);
        BoatVec3 engine = boat_vec3_transform(
            boat_vec3_mul(q, (BoatVec3) { .55f, .65f, .9f }), boat_mat4_rotate_y(-b->engine_angle));
        engine = boat_vec3_add(engine, (BoatVec3) { 0, .4f, 1.6f });
        CHECK(boat_vec3_dist(point(p.engine, q), boat_vec3_add(base, rotate(engine, b))) < .00003f);
    }
    // Each new airborne particle is born at the rolled rail (or lifted to the waterline).
    // A symmetric numerical derivative checks inherited vertical attachment velocity.
    BoatVec2 right = { cosf(b->heading), sinf(b->heading) };
    BoatVec2 flow = boat_water_current(session->world.water, b->position);
    float slip = boat_vec2_dot(boat_vec2_sub(b->velocity, flow), right);
    for (int i = 0; i < BOAT_WATER_PARTICLES; ++i) {
        const BoatWaterParticle *w = &view->water[i];
        if (!w->spray || w->lifetime <= 0 || w->age != 0)
            continue;
        bool matched = false;
        for (int side = -1; side <= 1; side += 2) {
            BoatVec3 local = { -side * 1.05f, .25f, -.4f };
            BoatVec3 origin = boat_vec3_add(base, rotate(local, b));
            if (boat_vec2_dist(w->position, (BoatVec2) { -origin.x, origin.z }) > .00003f)
                continue;
            float surface
                = boat_water_query(session->world.water, w->position, boat_session_time(session))
                      .height;
            CHECK(fabsf(w->height - fmaxf(surface + .03f, origin.y)) < .00003f);
            Boat plus = *b, minus = *b;
            const float epsilon = .001f;
            plus.roll += epsilon * b->roll_velocity;
            minus.roll -= epsilon * b->roll_velocity;
            plus.pitch += epsilon * b->pitch_velocity;
            minus.pitch -= epsilon * b->pitch_velocity;
            float vertical = b->vertical_velocity
                + (rotate(local, &plus).y - rotate(local, &minus).y) / (2 * epsilon);
            float variation = (float)((view->emission * 37u) % 101u) / 100;
            float strength = fabsf(slip) > .9f ? 1 : fmaxf(b->planing, b->wave_spray);
            float expected = (2 + variation * 2 + fminf(fabsf(slip) * .25f, 1.5f)) * strength
                + vertical + (boat_water_displaced(session->world.water) ? b->wave_spray : 0);
            CHECK(fabsf(w->lift - expected) < .0002f);
            matched = true;
        }
        CHECK(matched);
    }
    WaterfrontSceneFrame frame;
    boat_scene_frame(SESSION_VIEW(session), view, &session->world, BOAT_CAMERA_DEFAULT, &frame);
    CHECK(boat_vec3_dist(frame.camera.up, (BoatVec3) { 0, 1, 0 }) < .000001f);
    CHECK(boat_vec3_dist(frame.player.engine.position, p.engine.position) < .000001f);
    return 0;
}

static int capture(Renderer3D *cpu, BoatCpuView *cpu_view, const BoatSession *session,
    BoatCamera camera, const char *path, bool ghost)
{
    const Boat *b = &session->boat;
    BoatColor pixels[320 * 200];
    BoatViewState view = boat_session_view(session), opponent = view;
    opponent.boat.position.x += 7 * sinf(b->heading) + 3 * cosf(b->heading);
    opponent.boat.position.y += -7 * cosf(b->heading) + 3 * sinf(b->heading);
    BoatVec3 cloth_shift = { -(opponent.boat.position.x - b->position.x), 0,
        opponent.boat.position.y - b->position.y };
    BoatFlag cloth = session->presentation.flag;
    for (int i = 0; i < BOAT_FLAG_POINTS; ++i) {
        cloth.surface.points[i] = boat_vec3_add(cloth.surface.points[i], cloth_shift);
        cloth.previous[i] = boat_vec3_add(cloth.previous[i], cloth_shift);
    }
    CHECK(boat_draw_with_ghost(cpu, cpu_view, pixels, 320, 200, &view, &session->presentation,
        &session->world, camera, ghost ? &opponent : NULL, &cloth, .6f));
    CHECK(boat_image_write_png_rgba(path, 320, 200, (const uint8_t *)pixels));
    return 0;
}

int main(int argc, char **argv)
{
    load_scenery();
    const char *output = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--gpu")) {
            fprintf(stderr, "boat_banking_review is CPU-only; --gpu is no longer supported.\n");
            return 2;
        } else if (!strcmp(argv[i], "--output") && i + 1 < argc)
            output = argv[++i];
        else {
            fprintf(stderr, "Usage: boat_banking_review [--output DIR]\n");
            return 2;
        }
    }
    if (output)
        CHECK(boat_file_make_directory(output));
    Renderer3D cpu = { 0 };
    BoatCpuView cpu_view = { 0 };
    const char *names[] = { "straight", "left", "right", "reversal", "coast", "wave-peak" };
    for (int fixture = 0; fixture < 6; ++fixture) {
        int scenario = fixture == 5 ? 2 : fixture;
        BoatSession boat, selected;
        banking_fixture_reset(&boat, scenario);
        if (fixture == 5)
            boat.world.water = boat_water_gentle();
        selected = boat;
        float peak = 0;
        int selected_tick = 0;
        int ticks = banking_fixture_ticks(scenario);
        for (int tick = 0; tick < ticks; ++tick) {
            CHECK(fabsf(boat.boat.position.x) + 3 < BOAT_BASIN_HALF_X
                && fabsf(boat.boat.position.y) + 3 < BOAT_BASIN_HALF_Z);
            boat_session_step(&boat,
                (BoatInput) { .steering_rate = banking_fixture_input(&boat.boat, scenario, tick) });
            CHECK(pose_check(&boat) == 0);
            CHECK(isfinite(boat.boat.roll) && fabsf(boat.boat.roll) < 30 * BOAT_DEG2RAD);
            bool select = fixture >= 4 ? fabsf(boat.boat.roll) > peak
                : fixture == 3         ? tick == 599
                                       : tick == ticks - 1;
            if (select) {
                selected = boat;
                selected_tick = tick + 1;
                peak = fabsf(boat.boat.roll);
            }
        }
        if (fixture == 0)
            CHECK(fabsf(selected.boat.roll) < .000001f);
        if (fixture == 1 || fixture == 2)
            CHECK((fixture == 1 ? -1 : 1) * selected.boat.roll > BOAT_DEG2RAD);
        if (fixture >= 4)
            CHECK(peak > BOAT_DEG2RAD);
        printf("%s tick=%d roll_deg=%.6f rate_deg_s=%.6f\n", names[fixture], selected_tick,
            selected.boat.roll * BOAT_RAD2DEG, selected.boat.roll_velocity * BOAT_RAD2DEG);
        if (output)
            for (int view = 0; view < 3; ++view) {
                BoatCamera camera
                    = view == 0 ? BOAT_CAMERA_DEFAULT : (BoatCamera) { .distance = 8, .height = 4 };
                BoatSession shown = selected;
                if (view == 2)
                    shown.presentation.camera_heading = shown.boat.heading + .65f;
                char path[2048];
                CHECK(snprintf(path, sizeof(path), "%s/%s-%s.png", output, names[fixture],
                          view == 0       ? "default"
                              : view == 1 ? "rear"
                                          : "side")
                    < (int)sizeof(path));
                CHECK(capture(&cpu, &cpu_view, &shown, camera, path, false) == 0);
                if (fixture == 2 && view == 1) {
                    CHECK(snprintf(path, sizeof(path), "%s/banked-ghost.png", output)
                        < (int)sizeof(path));
                    CHECK(capture(&cpu, &cpu_view, &shown, camera, path, true) == 0);
                }
            }
    }
    // Probe wrap/gimbal neighborhoods explicitly, in addition to the driven headings.
    const float headings[] = { 0, BOAT_PI / 2, -BOAT_PI / 2, BOAT_PI - .0001f, -BOAT_PI + .0001f };
    for (int i = 0; i < 5; ++i)
        for (int sign = -1; sign <= 1; sign += 2) {
            BoatSession b;
            boat_session_init(&b, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
            b.boat.heading = headings[i];
            b.boat.roll = sign * 29 * BOAT_DEG2RAD;
            b.boat.pitch = .2f;
            b.boat.engine_angle = .4f;
            CHECK(pose_check(&b) == 0);
        }
    // The wave turn found an asin precision loss near a side-on heading; keep
    // the tight attachment tolerance and exercise exact/near gimbal neighborhoods.
    for (int sign = -1; sign <= 1; sign += 2) {
        const float offsets[] = { 0, -.000001f, .000001f, -.002f, .002f };
        for (int i = 0; i < 5; ++i) {
            BoatSession b;
            boat_session_init(&b, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
            b.boat.heading = sign * (BOAT_PI / 2 + offsets[i]);
            b.boat.roll = .287961f;
            b.boat.pitch = i < 3 ? 0 : .00121496f;
            b.boat.engine_angle = .4f;
            CHECK(pose_check(&b) == 0);
        }
    }
    BoatSession entry;
    boat_turn_entry_reset(&entry);
    const int entry_ticks[] = { 0, 12, 36, 60, 120, 180, 240 };
    for (int tick = 0; tick <= 240; ++tick) {
        CHECK(pose_check(&entry) == 0);
        bool selected = false;
        for (int i = 0; i < 7; ++i)
            selected |= tick == entry_ticks[i];
        if (output && selected)
            for (int view = 0; view < 2; ++view) {
                BoatSession shown = entry;
                if (view)
                    shown.presentation.camera_heading = shown.boat.heading + .65f;
                BoatCamera camera
                    = view ? (BoatCamera) { .distance = 8, .height = 4 } : BOAT_CAMERA_DEFAULT;
                char path[2048];
                CHECK(snprintf(path, sizeof(path), "%s/entry-%04dms-%s.png", output,
                          tick * 1000 / 120, view ? "side" : "default")
                    < (int)sizeof(path));
                CHECK(capture(&cpu, &cpu_view, &shown, camera, path, false) == 0);
            }
        if (tick < 240)
            boat_turn_entry_step(&entry, tick, 1);
    }
    const float exit_wheels[] = { .25f, .55f, 1 };
    const char *exit_names[] = { "quarter", "half", "full" };
    for (int trial = 0; trial < 3; ++trial) {
        BoatSession b;
        banking_exit_reset(&b);
        for (int tick = 0; tick < BANKING_EXIT_TICKS; ++tick) {
            banking_exit_step(&b, exit_wheels[trial], tick);
            CHECK(pose_check(&b) == 0);
            int since = tick + 1 - BANKING_EXIT_HOLD_TICKS;
            if (!output || since < 0 || since > 180 || since % 60 != 0)
                continue;
            for (int view = 0; view < 2; ++view) {
                char path[2048];
                CHECK(snprintf(path, sizeof(path), "%s/exit-%s-%04dms-%s.png", output,
                          exit_names[trial], since * 1000 / 120, view ? "rear" : "default")
                    < (int)sizeof(path));
                BoatCamera camera
                    = view ? (BoatCamera) { .distance = 8, .height = 4 } : BOAT_CAMERA_DEFAULT;
                CHECK(capture(&cpu, &cpu_view, &b, camera, path, false) == 0);
            }
        }
    }
    boat_cpu_view_destroy(&cpu_view);
    renderer3d_destroy(&cpu);
    test_worlds_close();
    return 0;
}
