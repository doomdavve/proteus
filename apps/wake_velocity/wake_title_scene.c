#include "wake_velocity/wake_title_scene.h"

#include "core/boat.h"
#include "core/boat_cargo.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "core/boat_model.h"
#include "core/boat_quay.h"
#include "core/boat_view_state.h"
#include "core/boat_water.h"
#include "core/boat_world.h"
#include "platform/boat_assets.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cargo_view.h"
#include "render/boat_dinghy.h"
#include "render/boat_flag.h"
#include "render/boat_presentation.h"
#include "render/boat_screen_layout.h"
#include "render/boat_view.h"
#include "render/waterfront_lighting.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_calls_save.h"
#include "session/boat_made_worlds.h"
#include "wake_velocity/boat_title.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_velocity_sdl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Default late-afternoon ("halv fem") lighting when the title setting is DAY.
#define TITLE_DEFAULT_HOUR 16.5f
#define TITLE_LOGICAL_WIDTH 320
#define TITLE_LOGICAL_HEIGHT 200
#define TITLE_CAMERA_DISTANCE 19.5f
#define TITLE_CAMERA_HEIGHT 6.0f
#define TITLE_CAMERA_ASIDE 4.5f
#define TITLE_CAMERA_ANGLE_OFFSET -0.55f

struct WakeTitleSceneState {
    WakeSdlHost *host;
    BoatWorldPack *pack;
    BoatWorld world;
    BoatVisitorQuay quays[BOAT_QUAYS_MAX];
    unsigned quay_count;
    int moored_quay;
    BoatVec2 boat_pos;
    float boat_heading;
    float base_camera_heading;
    bool saved_world_tick_set;
    uint64_t saved_world_tick;
    WakeSdlRenderer *renderer;
    WakeSdlConfig renderer_config;
    WakeTitleScene applied;
    bool has_applied;
    bool keep_live;
    int last_target_width;
    int last_target_height;
    bool last_scene_filtered;
    BoatModel dinghy_model;
    WakeTitleHandoff last_pose;
};

typedef struct {
    BoatWorldPack *pack;
    WakeSdlRenderer *renderer;
    WakeSdlConfig config;
    bool has_renderer;
} WakeTitleLiveSlot;

static WakeTitleLiveSlot live_handoff;

static bool load_halvfem_pack(BoatWorldPack *pack)
{
    char path[4096];
    BoatWorldPackFailure failure = { 0 };
    if (boat_asset_path(path, sizeof(path), "worlds/lofoten/world.pack")
        && boat_world_pack_load(pack, path, &failure)) {
        return true;
    }
    return boat_world_pack_load(pack, "assets/worlds/lofoten/world.pack", &failure);
}

static const BoatVisitorQuay *saved_title_quay(
    WakeTitleSceneState *s, const char *data_dir, float *saved_heading)
{
    if (!data_dir || !data_dir[0])
        return NULL;
    char path[1100];
    if (!boat_world_file(data_dir, "lofoten", false, BOAT_MADE_FAVOURS, path, sizeof(path)))
        return NULL;
    BoatVec2 anchor = { 0 };
    float heading = 0.0f;
    bool tick_set = false;
    uint64_t tick = 0;
    const bool anchored = boat_calls_saved_anchor(path, &anchor, &heading, &tick_set, &tick);
    if (tick_set) {
        s->saved_world_tick_set = true;
        s->saved_world_tick = tick;
    }
    if (!anchored)
        return NULL;
    const BoatVisitorQuay *best = NULL;
    float best_dist = 350.0f;
    for (unsigned k = 0; k < s->quay_count; ++k) {
        const BoatVisitorQuay *q = &s->quays[k];
        if (!q->valid)
            continue;
        float dist = hypotf(anchor.x - q->wall.x, anchor.y - q->wall.y);
        if (dist < best_dist) {
            best = q;
            best_dist = dist;
        }
    }
    if (best && saved_heading)
        *saved_heading = heading;
    return best;
}

static void resolve_title_pose(WakeTitleSceneState *s, const char *data_dir)
{
    s->moored_quay = -1;
    s->boat_pos = s->pack->definition.spawn;
    s->boat_heading = 0.0f;
    s->base_camera_heading = s->boat_heading;
    s->saved_world_tick_set = false;
    s->saved_world_tick = 0;

    const BoatSceneWorkBoat dinghy_spec = { .model = BOAT_SCENE_WORK_MODEL_SKIFF,
        .length = 3.2f,
        .beam = 1.5f,
        .engines = 1,
        .thrust = 1.65f,
        .support_fore = 1,
        .support_across = .48f,
        .pitch_inertia = 1.3f,
        .roll_inertia = .32f,
        .engine_arm = 1.45f,
        .wake_scale = .35f,
        .planing_mode = BOAT_SCENE_PLANING_DISPLACEMENT };
    BoatCargoWorkboat dinghy = boat_cargo_workboat_from(&dinghy_spec);
    BoatHandling handling = boat_cargo_handling(&dinghy);
    handling.open_rail = true;

    s->quay_count = boat_quay_resolve(&s->pack->world, &s->world, NULL, s->quays);
    float saved_heading = 0.0f;
    const BoatVisitorQuay *target = saved_title_quay(s, data_dir, &saved_heading);
    const bool has_saved = target != NULL;
    if (!target)
        target = boat_quay_for_place(s->quays, s->quay_count, 0);
    if (!target)
        return;

    const float preferred_heading = has_saved ? saved_heading : target->heading;
    if (boat_quay_berth_pose(
            target, &s->world, &handling, preferred_heading, 0.0, &s->boat_pos, &s->boat_heading)) {
        s->moored_quay = (int)(target - s->quays);
    } else {
        (void)boat_quay_approach_launch(
            target, &s->world, &handling, 0.0, &s->boat_pos, &s->boat_heading);
    }
    // Look from open water inward toward the framed village's guest quay at a 3/4 angle.
    BoatVec2 inward = { -target->outward.x, -target->outward.y };
    s->base_camera_heading = atan2f(inward.x, -inward.y) + TITLE_CAMERA_ANGLE_OFFSET;
}

WakeTitleSceneState *wake_title_scene_open(WakeSdlHost *host, const char *data_dir)
{
    wake_title_scene_discard_handoff();
    WakeTitleSceneState *s = calloc(1, sizeof(*s));
    if (!s)
        return NULL;
    s->host = host;
    s->pack = calloc(1, sizeof(*s->pack));
    if (!s->pack || !load_halvfem_pack(s->pack)) {
        free(s->pack);
        free(s);
        return NULL;
    }
    BoatWater water = boat_world_test_water(&s->pack->definition, true, false, false);
    boat_world_init(&s->world, &s->pack->resources, water);
    s->world.scene = &s->pack->life;
    resolve_title_pose(s, data_dir);
    return s;
}

void wake_title_scene_refresh(WakeTitleSceneState *state, const char *data_dir)
{
    if (!state || !state->pack)
        return;
    resolve_title_pose(state, data_dir);
    state->has_applied = false;
}

void wake_title_scene_close(WakeTitleSceneState *state)
{
    if (!state)
        return;
    if (state->keep_live && state->pack && state->pack->arena) {
        wake_title_scene_discard_handoff();
        live_handoff.pack = state->pack;
        live_handoff.renderer = state->renderer;
        live_handoff.config = state->renderer_config;
        live_handoff.has_renderer = state->renderer != NULL;
        state->pack = NULL;
        state->renderer = NULL;
    } else {
        // Destroy renderer first so all scenery views (boat_scenery_views) drop to zero before
        // leave.
        wake_sdl_renderer_destroy(state->renderer);
        state->renderer = NULL;
        if (state->pack) {
            (void)boat_world_pack_leave(state->pack);
            free(state->pack);
            state->pack = NULL;
        }
    }
    free(state);
}

static bool config_changed(const WakeTitleScene *a, const WakeTitleScene *b)
{
    if (a->resolution != b->resolution || a->smooth_edges != b->smooth_edges
        || a->classic_water != b->classic_water || a->lighting != b->lighting)
        return true;
    for (int i = 0; i < NORDIC_ROWS; ++i)
        if (a->nordic[i] != b->nordic[i])
            return true;
    return false;
}

static void title_lighting(
    unsigned lighting, bool has_saved_world_tick, float *daylight, float *hour, bool *hour_set)
{
    int h = boat_title_lighting_hour(lighting);
    if (h >= 0) {
        *daylight = WATERFRONT_DAYLIGHT_DAY;
        *hour = (float)h;
        *hour_set = true;
    } else if (lighting == BOAT_TITLE_LIGHTING_SUNSET) {
        *daylight = WATERFRONT_DAYLIGHT_SUNSET;
        *hour = 0.0f;
        *hour_set = false;
    } else if (lighting == BOAT_TITLE_LIGHTING_DUSK) {
        *daylight = WATERFRONT_DAYLIGHT_DUSK;
        *hour = 0.0f;
        *hour_set = false;
    } else if (has_saved_world_tick) {
        // Saved HALVFEM time-of-day drives the archipelago lighting cycle via view.props.
        *daylight = WATERFRONT_DAYLIGHT_DAY;
        *hour = 0.0f;
        *hour_set = false;
    } else {
        // Default DAY setting renders HALVFEM in warm late-afternoon "halv fem" light (16:30).
        *daylight = WATERFRONT_DAYLIGHT_DAY;
        *hour = TITLE_DEFAULT_HOUR;
        *hour_set = true;
    }
}

static BoatScreenMetrics title_metrics(
    const WakeTitleScene *scene, int target_width, int target_height)
{
    BoatScreenMetrics metrics = boat_screen_metrics(
        scene->resolution, TITLE_LOGICAL_WIDTH, TITLE_LOGICAL_HEIGHT, target_width, target_height);
    bool nordic = !scene->classic_water;
    if (nordic && metrics.scene_scale == 1) {
        metrics.reflection_width = TITLE_LOGICAL_WIDTH;
        metrics.reflection_height = TITLE_LOGICAL_HEIGHT;
    }
    int reflections = scene->nordic[NORDIC_REFLECTIONS];
    if (nordic && reflections == 1) {
        metrics.reflection_width /= 2;
        metrics.reflection_height /= 2;
    } else if (nordic && reflections == 2) {
        metrics.reflection_width = metrics.scene_width;
        metrics.reflection_height = metrics.scene_height;
    }
    return metrics;
}

bool wake_title_scene_prepare(WakeTitleSceneState *state, const WakeTitleScene *scene,
    int target_width, int target_height, bool *out_filtered)
{
    if (!state || !scene)
        return false;
    bool recreate
        = !state->renderer || !state->has_applied || config_changed(&state->applied, scene);
    if (recreate) {
        wake_sdl_renderer_destroy(state->renderer);
        state->renderer = NULL;
        float daylight = WATERFRONT_DAYLIGHT_DAY;
        float hour = TITLE_DEFAULT_HOUR;
        bool hour_set = true;
        title_lighting(scene->lighting, state->saved_world_tick_set, &daylight, &hour, &hour_set);
        WakeSdlConfig cfg = {
            .logical_width = TITLE_LOGICAL_WIDTH,
            .logical_height = TITLE_LOGICAL_HEIGHT,
            .cpu = false,
            .resolution = scene->resolution,
            .gpu_aa = scene->resolution == BOAT_RESOLUTION_LOW && scene->smooth_edges,
            .hdr = scene->resolution != BOAT_RESOLUTION_LOW,
            .nordic = !scene->classic_water,
            .nordic_options
            = { (float)scene->nordic[NORDIC_RIPPLES], (float)scene->nordic[NORDIC_GLINTS],
                (float)scene->nordic[NORDIC_COLOUR], (float)scene->nordic[NORDIC_STEPPING] },
            .daylight = daylight,
            .hour = hour,
            .hour_set = hour_set,
        };
        char err[256] = "";
        state->renderer = wake_sdl_renderer_create(state->host, &cfg, err, sizeof(err));
        if (!state->renderer) {
            fprintf(stderr, "Cannot prepare the title 3D scene: %s\n", err);
            return false;
        }
        state->renderer_config = cfg;
        state->applied = *scene;
        state->has_applied = true;
        state->last_target_width = 0;
        state->last_target_height = 0;
    }

    if (recreate || state->last_target_width != target_width
        || state->last_target_height != target_height) {
        BoatScreenMetrics metrics = title_metrics(scene, target_width, target_height);
        if (!wake_sdl_renderer_resize(state->renderer, &metrics))
            return false;
        state->last_target_width = target_width;
        state->last_target_height = target_height;
        state->last_scene_filtered = metrics.scene_filtered;
    }
    if (out_filtered)
        *out_filtered = state->last_scene_filtered;
    return true;
}

bool wake_title_scene_render(WakeTitleSceneState *state, const WakeTitleScene *scene)
{
    if (!state || !state->renderer || !scene)
        return false;

    const double t = scene->time;
    Boat boat = {
        .position = state->boat_pos,
        .heading = state->boat_heading,
        .motion_state = BOAT_WATERBORNE,
    };
    BoatWaterSample w = boat_water_query_borrowed(&state->world.water, boat.position, t);
    boat.height = w.height;
    float fx = sinf(boat.heading), fz = -cosf(boat.heading);
    float rx = cosf(boat.heading), rz = sinf(boat.heading);
    float ny = w.normal.y > 0.1f ? w.normal.y : 1.0f;
    boat.pitch = 0.7f * atan2f(-(w.normal.x * fx + w.normal.z * fz), ny);
    boat.roll = 0.7f * atan2f(w.normal.x * rx + w.normal.z * rz, ny);

    // Build the HALVFEM wooden dinghy + stern flag in props so it matches story mode.
    double breeze_hour = TITLE_DEFAULT_HOUR;
    int explicit_hour = boat_title_lighting_hour(scene->lighting);
    if (explicit_hour >= 0)
        breeze_hour = (double)explicit_hour;
    else if (scene->lighting == BOAT_TITLE_LIGHTING_DUSK)
        breeze_hour = 21.0;
    else if (scene->lighting == BOAT_TITLE_LIGHTING_SUNSET)
        breeze_hour = 19.5;
    else if (state->saved_world_tick_set)
        breeze_hour = boat_archipelago_hour(boat_tick_seconds(state->saved_world_tick));
    boat_cargo_view_dinghy(&state->dinghy_model, &boat, t, false);
    BoatFlag flag = { .breeze = boat_archipelago_breeze(state->world.definition, breeze_hour) };
    boat_flag_reset(&flag, boat_pose_hull(&boat), boat_pose_velocity(&boat), t);
    boat_crew_flag(&state->dinghy_model, &boat, &flag.surface, false);

    BoatViewProps props = { 0 };
    if (scene->lighting == BOAT_TITLE_LIGHTING_DAY && state->saved_world_tick_set)
        props = boat_archipelago_lighting(boat_tick_seconds(state->saved_world_tick));
    props.solids = &state->dinghy_model.mesh;
    props.hide_player = true;

    BoatViewState view = {
        .skin = BOAT_SKIN_SWEDEN,
        .boat = boat,
        .time = t,
        .scene = state->world.scene,
        .props = &props,
        .mooring = {
            .quays = state->quays,
            .quay_count = state->quay_count,
            .moored = state->moored_quay >= 0,
            .moored_quay = state->moored_quay,
            .pin_position = state->boat_pos,
            .pin_heading = state->boat_heading,
            .hull_length = 3.2f,
            .hull_beam = 1.5f,
            .hull_freeboard = 0.38f,
            .beside_quay = -1,
            .greeter_cast_index = -1,
        },
    };

    // Gentle, deterministic camera sway over open water, framing the dinghy and Saltvika quay
    // toward the right half of the screen so the floating lower-left menu sits over open water.
    float cam_heading = state->base_camera_heading + 0.035f * sinf((float)(t * 0.23));
    BoatPresentation presentation = { .camera_heading = cam_heading };
    BoatCamera camera = {
        .distance = TITLE_CAMERA_DISTANCE + 0.55f * sinf((float)(t * 0.17 + 0.8)),
        .height = TITLE_CAMERA_HEIGHT + 0.22f * sinf((float)(t * 0.31 + 1.4)),
        .fixed_fov = true,
        .aside
        = { -cosf(cam_heading) * TITLE_CAMERA_ASIDE, -sinf(cam_heading) * TITLE_CAMERA_ASIDE },
    };

    state->last_pose = (WakeTitleHandoff) {
        .valid = true,
        .camera_heading = cam_heading,
        .distance = camera.distance,
        .height = camera.height,
        .aside = camera.aside,
        .boat_position = state->boat_pos,
        .boat_heading = state->boat_heading,
        .time = t,
    };

    return wake_sdl_renderer_draw_scene(state->renderer, &view, &presentation, &state->world,
        camera, NULL, NULL, NULL, 0.0f, false);
}

bool wake_title_scene_handoff(const WakeTitleSceneState *state, WakeTitleHandoff *out)
{
    if (!state || !out || !state->last_pose.valid)
        return false;
    *out = state->last_pose;
    return true;
}

void wake_title_scene_keep(WakeTitleSceneState *state)
{
    if (state)
        state->keep_live = true;
}

BoatWorldPack *wake_title_scene_take_pack(void)
{
    BoatWorldPack *pack = live_handoff.pack;
    live_handoff.pack = NULL;
    return pack;
}

static bool renderer_config_matches(const WakeSdlConfig *a, const WakeSdlConfig *b)
{
    if (a->logical_width != b->logical_width || a->logical_height != b->logical_height
        || a->cpu != b->cpu || a->resolution != b->resolution || a->gpu_aa != b->gpu_aa
        || a->hdr != b->hdr || a->nordic != b->nordic)
        return false;
    if (a->nordic) {
        for (int i = 0; i < 4; ++i)
            if (a->nordic_options[i] != b->nordic_options[i])
                return false;
    }
    return true;
}

WakeSdlRenderer *wake_title_scene_take_renderer(const WakeSdlConfig *config)
{
    WakeSdlRenderer *r = live_handoff.renderer;
    bool ok = r && live_handoff.has_renderer && config
        && renderer_config_matches(&live_handoff.config, config);
    live_handoff.renderer = NULL;
    live_handoff.has_renderer = false;
    if (ok)
        return r;
    if (r)
        wake_sdl_renderer_destroy(r);
    return NULL;
}

void wake_title_scene_discard_handoff(void)
{
    // Destroy renderer first so boat_scenery_views drops to zero before leaving the pack.
    if (live_handoff.renderer) {
        wake_sdl_renderer_destroy(live_handoff.renderer);
        live_handoff.renderer = NULL;
    }
    live_handoff.has_renderer = false;
    if (live_handoff.pack) {
        (void)boat_world_pack_leave(live_handoff.pack);
        free(live_handoff.pack);
        live_handoff.pack = NULL;
    }
}
