#include "core/boat_math.h"
#include "platform/boat_image.h"
#include "render/boat_view.h"
#include "support/boat_test_session.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void advance(BoatSession *session, const char *scenario, int tick)
{
    Boat *boat = &session->boat;
    float t = tick * BOAT_STEP;
    if (strcmp(scenario, "idle") != 0)
        boat->throttle = strcmp(scenario, "reverse") == 0 ? -.65f : 1;
    float steering = strcmp(scenario, "turn") == 0 && t > 3 ? .7f : 0;
    boat_session_step(session,
        (BoatInput) { .steering_rate = boat_clamp((steering - boat->wheel) / BOAT_STEP, -1, 1) });
}

static View3D camera_for(const Boat *boat, const char *angle)
{
    BoatVec3 target = { -boat->position.x, boat->height + 1.15f, boat->position.y + .4f };
    BoatVec3 eye = strcmp(angle, "front") == 0 ? (BoatVec3) { 4.5f, 2.5f, -5.5f }
        : strcmp(angle, "side") == 0           ? (BoatVec3) { 6.5f, 1.3f, 0 }
                                               : (BoatVec3) { 4.5f, 5.5f, 4.5f };
    BoatVec3 offset = boat_vec3_transform(eye, boat_mat4_rotate_y(boat->heading));
    return (View3D) { .position = boat_vec3_add(target, offset),
        .target = target,
        .up = { 0, 1, 0 },
        .vertical_fov = 45 * BOAT_DEG2RAD,
        .near_plane = .1f,
        .far_plane = 1500 };
}

static void usage(void)
{
    fprintf(stderr,
        "Usage: boat_flag_review --screenshot FILE [--scenario idle|cruise|turn|reverse] "
        "[--renderer cpu] [--time 0..60] [--low-resolution] "
        "[--skin sweden|finland|denmark|norway|explorer|cabin|grodan] [--angle "
        "front|side|rear]\n");
}

int main(int argc, char **argv)
{
    const char *scenario = "idle", *screenshot = NULL;
    unsigned int skin = BOAT_SKIN_SWEDEN;
    const char *angle = "rear";
    int width = 960, height = 600;
    float time = 5;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc)
            scenario = argv[++i];
        else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
            screenshot = argv[++i];
        else if (strcmp(argv[i], "--skin") == 0 && i + 1 < argc) {
            if (!boat_skin_parse(argv[++i], &skin))
                return 2;
        } else if (strcmp(argv[i], "--angle") == 0 && i + 1 < argc)
            angle = argv[++i];
        else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc)
            time = strtof(argv[++i], NULL);
        else if (strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            const char *renderer = argv[++i];
            if (strcmp(renderer, "gpu") == 0) {
                fprintf(stderr,
                    "boat_flag_review is CPU-only; --renderer gpu is no longer supported.\n");
                usage();
                return 2;
            }
            if (strcmp(renderer, "cpu") != 0) {
                usage();
                return 2;
            }
        } else if (strcmp(argv[i], "--frames") == 0) {
            fprintf(stderr, "boat_flag_review is CPU-only; --frames is no longer supported.\n");
            usage();
            return 2;
        } else if (strcmp(argv[i], "--low-resolution") == 0) {
            width = 320;
            height = 200;
        } else {
            usage();
            return 2;
        }
    }
    if ((strcmp(angle, "front") && strcmp(angle, "side") && strcmp(angle, "rear")) || !screenshot
        || !isfinite(time) || time < 0 || time > 60
        || (strcmp(scenario, "idle") && strcmp(scenario, "cruise") && strcmp(scenario, "turn")
            && strcmp(scenario, "reverse"))) {
        usage();
        return 2;
    }
    BoatSession boat;
    boat_session_init(&boat, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
    for (int tick = 0; tick < (int)roundf(time / BOAT_STEP); ++tick)
        advance(&boat, scenario, tick);
    Renderer3D cpu = { 0 };
    BoatColor *pixels = calloc((size_t)width * (size_t)height, sizeof(*pixels));
    if (!pixels) {
        test_worlds_close();
        return 1;
    }
    WaterfrontPlayerState player = { 0 };
    BoatViewState view = boat_session_view(&boat);
    view.skin = skin;
    boat_player_pose(&view, &boat.presentation.flag, &player);
    View3D camera = camera_for(&boat.boat, angle);
    for (int i = 0; i < width * height; ++i)
        pixels[i] = (BoatColor) { 56, 78, 91, 255 };
    bool ok = renderer3d_begin(&cpu, pixels, width, height, camera, (BoatVec3) { -1, 3, 2 });
    if (ok) {
        renderer3d_draw_mesh(&cpu, boat_skin_mesh(skin, BOAT_SKIN_HULL), player.hull);
        renderer3d_draw_mesh(&cpu, boat_skin_mesh(skin, BOAT_SKIN_COCKPIT), player.cabin);
        for (int side = -1; boat_skin_outboards(skin) && side <= 1; side += 2)
            renderer3d_draw_mesh(&cpu, boat_skin_mesh(skin, BOAT_SKIN_ENGINE),
                boat_skin_outboard_pose(player.hull, player.engine, side));
        BoatFlagMesh flag_storage;
        Mesh3D flag = boat_flag_skin_mesh(&player.flag, skin, &flag_storage);
        renderer3d_draw_mesh(&cpu, &flag, (Transform3D) { .scale = { 1, 1, 1 } });
        ok = boat_image_write_png_rgba(screenshot, width, height, (const uint8_t *)pixels);
    }
    renderer3d_destroy(&cpu);
    free(pixels);
    test_worlds_close();
    return ok ? 0 : 1;
}
