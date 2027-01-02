#include "core/boat_cargo.h"
#include "core/boat_map.h"
#include "core/boat_math.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_traffic.h"

#include <math.h>
#include <string.h>

static const BoatVec3 crane_base = { -4, 5.5f, 3 };

static const BoatCargoWorkboat workboats[] = {
    { .id = "flat_deck",
        .model = BOAT_SCENE_WORK_MODEL_FLAT_DECK,
        .visual = { .length = 4.6f,
            .beam = 2.6f,
            .draft = .4f,
            .freeboard = .75f,
            .engines = 1,
            .work_deck = true },
        .hull = { 2.3f, 2.3f, 1.3f, 5 },
        .thrust = 3.1f,
        .handling = { .thrust = 3.1f },
        .has_deck = true,
        .deck_x = BOAT_CARGO_DECK_X,
        .deck_y = BOAT_CARGO_DECK_Y,
        .deck_z = BOAT_CARGO_DECK_Z,
        .berth_left = BOAT_CARGO_BERTH_LEFT,
        .berth_right = BOAT_CARGO_BERTH_RIGHT,
        .berth_front = BOAT_CARGO_BERTH_FRONT,
        .berth_back = BOAT_CARGO_BERTH_BACK },
};

const BoatCargoWorkboat *boat_cargo_workboat(unsigned preset)
{
    unsigned count = (unsigned)(sizeof(workboats) / sizeof(workboats[0]));
    return &workboats[preset < count ? preset : 0];
}

BoatHandling boat_cargo_handling(const BoatCargoWorkboat *wb)
{
    BoatHandling h = wb ? wb->handling : workboats[0].handling;
    h.hull = wb ? &wb->hull : &workboats[0].hull;
    return h;
}

bool boat_cargo_workboat_equal(const BoatCargoWorkboat *a, const BoatCargoWorkboat *b)
{
    if (!a || !b)
        return a == b;
    return strcmp(a->id, b->id) == 0 && a->model == b->model
        && boat_model_spec_equal(&a->visual, &b->visual) && a->hull.bow == b->hull.bow
        && a->hull.stern == b->hull.stern && a->hull.half_beam == b->hull.half_beam
        && a->hull.yaw_inertia == b->hull.yaw_inertia && a->thrust == b->thrust
        && a->handling.thrust == b->handling.thrust
        && a->handling.support_fore == b->handling.support_fore
        && a->handling.support_across == b->handling.support_across
        && a->handling.pitch_inertia == b->handling.pitch_inertia
        && a->handling.roll_inertia == b->handling.roll_inertia
        && a->handling.engine_arm == b->handling.engine_arm
        && a->handling.drag_linear == b->handling.drag_linear
        && a->handling.drag_quadratic == b->handling.drag_quadratic
        && a->handling.planing_enter == b->handling.planing_enter
        && a->handling.planing_exit == b->handling.planing_exit
        && a->handling.lateral_grip == b->handling.lateral_grip
        && a->handling.max_engine_angle == b->handling.max_engine_angle
        && a->handling.wake_scale == b->handling.wake_scale
        && a->handling.response == b->handling.response
        && a->handling.precision_speed == b->handling.precision_speed
        && a->handling.displacement == b->handling.displacement
        && a->handling.precision_active == b->handling.precision_active
        && a->has_deck == b->has_deck && a->deck_x == b->deck_x && a->deck_y == b->deck_y
        && a->deck_z == b->deck_z && a->berth_left == b->berth_left
        && a->berth_right == b->berth_right && a->berth_front == b->berth_front
        && a->berth_back == b->berth_back;
}

BoatCargoWorkboat boat_cargo_workboat_from_scene(const BoatSceneDefinition *scene, unsigned index)
{
    if (!scene || !scene->work_boat_count)
        return *boat_cargo_workboat(scene ? scene->work_boat : 0);
    return boat_cargo_workboat_from(&scene->work_boats[index < scene->work_boat_count ? index : 0]);
}

BoatCargoWorkboat boat_cargo_workboat_from(const BoatSceneWorkBoat *src)
{
    BoatModelSpec spec = boat_scene_work_boat_spec(src);
    bool flat = src->model == BOAT_SCENE_WORK_MODEL_FLAT_DECK;
    float yaw = src->yaw_inertia > 0
        ? src->yaw_inertia
        : (flat ? 5.0f : boat_clamp(spec.length * spec.length * .10f, 1.2f, 35.0f));
    float thrust = src->thrust > 0 ? src->thrust : (flat ? 3.1f : 2.05f);
    BoatCargoWorkboat wb = {
        .model = src->model,
        .visual = spec,
        .hull = { spec.length * .5f, spec.length * .5f, spec.beam * .5f, yaw },
        .thrust = thrust,
        .handling = {
            .thrust = thrust,
            .support_fore = src->support_fore,
            .support_across = src->support_across,
            .pitch_inertia = src->pitch_inertia,
            .roll_inertia = src->roll_inertia,
            .engine_arm = src->engine_arm,
            .drag_linear = src->drag_linear,
            .drag_quadratic = src->drag_quadratic,
            .planing_enter = src->planing_enter,
            .planing_exit = src->planing_exit,
            .lateral_grip = src->lateral_grip,
            .max_engine_angle = src->max_engine_angle,
            .wake_scale = src->wake_scale,
            .response = src->response,
            .precision_speed = src->precision_speed,
            .displacement = src->planing_mode == BOAT_SCENE_PLANING_DISPLACEMENT,
        },
        .has_deck = src->has_deck || flat,
        .deck_x = src->has_deck ? src->deck_x : (flat ? BOAT_CARGO_DECK_X : 0),
        .deck_y = src->has_deck ? src->deck_y : (flat ? BOAT_CARGO_DECK_Y : 0),
        .deck_z = src->has_deck ? src->deck_z : (flat ? BOAT_CARGO_DECK_Z : 0),
        .berth_left = src->has_berth ? src->berth_left : BOAT_CARGO_BERTH_LEFT,
        .berth_right = src->has_berth ? src->berth_right : BOAT_CARGO_BERTH_RIGHT,
        .berth_front = src->has_berth ? src->berth_front
                                      : (flat ? BOAT_CARGO_BERTH_FRONT : -(spec.length * .5f + 1.2f)),
        .berth_back = src->has_berth ? src->berth_back
                                     : (flat ? BOAT_CARGO_BERTH_BACK : spec.length * .5f + 2.7f),
    };
    memcpy(wb.id, src->id, sizeof(wb.id));
    return wb;
}

BoatCargoWorkboat boat_cargo_scene_start_boat(const BoatSceneDefinition *scene)
{
    if (!scene || !scene->work_boat_count)
        return *boat_cargo_workboat(scene ? scene->work_boat : 0);
    return boat_cargo_workboat_from_scene(scene, scene->work_boat_start);
}

void boat_cargo_reset(BoatCargoSandbox *s) { boat_cargo_reset_at(s, (BoatVec2) { 0 }); }

void boat_cargo_reset_at(BoatCargoSandbox *s, BoatVec2 mooring)
{
    BoatSceneWorkSite site = { .x = mooring.x, .z = mooring.y };
    boat_cargo_reset_sites(s, &site, 1);
}

bool boat_cargo_reset_sites(BoatCargoSandbox *s, const BoatSceneWorkSite *sites, unsigned count)
{
    return boat_cargo_reset_sites_with(s, 0, sites, count);
}

bool boat_cargo_reset_sites_with(
    BoatCargoSandbox *s, unsigned workboat, const BoatSceneWorkSite *sites, unsigned count)
{
    return boat_cargo_reset_sites_boat(s, boat_cargo_workboat(workboat), sites, count);
}

bool boat_cargo_reset_sites_boat(BoatCargoSandbox *s, const BoatCargoWorkboat *workboat,
    const BoatSceneWorkSite *sites, unsigned count)
{
    const BoatCargoWorkboat *wb = workboat ? workboat : boat_cargo_workboat(0);
    *s = (BoatCargoSandbox) {
        .cargo = { .state = BOAT_CARGO_PAD, .load = 1 }, .moored = true, .boat = *wb
    };
    if (!count || count > BOAT_SCENE_WORK_SITES)
        return false;
    s->crane_count = count;
    s->active = count;
    unsigned source = count;
    for (unsigned i = 0; i < count; ++i) {
        s->cranes[i] = (BoatCargoCrane) { .origin = { -sites[i].x, 0, sites[i].z },
            .heading = sites[i].heading,
            .angle = -2.819842f,
            .reach = 3.162278f,
            .rope = 3.2f,
            .preset = sites[i].preset,
            .hidden = sites[i].hidden };
        if (s->active == count && !sites[i].hidden
            && (sites[i].preset == BOAT_SCENE_WORK_SERVICE_PLATFORM
                || sites[i].preset == BOAT_SCENE_WORK_QUAY))
            s->active = i;
        if (source == count && !sites[i].hidden
            && sites[i].preset == BOAT_SCENE_WORK_SERVICE_PLATFORM)
            source = i;
    }
    if (s->active == count) {
        s->active = 0;
        return false;
    }
    s->has_crate = source < count;
    s->source = s->has_crate ? source : s->active;
    s->cargo.pad = (unsigned char)s->source;
    s->cargo.support
        = (BoatCargoSupport) { .kind = BOAT_CARGO_SUPPORT_PAD, .pad = (unsigned char)s->source };
    s->cargo.position = boat_cargo_site_point(&s->cranes[s->source], (BoatVec3) { -5, 1.4f, 0 });
    return true;
}

static void event(BoatCargoSandbox *s, BoatCargoEventKind kind, unsigned site)
{
    if (s->event_count < BOAT_CARGO_EVENTS)
        s->events[s->event_count++] = (BoatCargoEvent) { kind, site, s->cargo.load };
}

unsigned boat_cargo_take_events(BoatCargoSandbox *s, BoatCargoEvent *events, unsigned capacity)
{
    unsigned count = s->event_count < capacity ? s->event_count : capacity;
    memcpy(events, s->events, count * sizeof(events[0]));
    memmove(s->events, s->events + count, (s->event_count - count) * sizeof(events[0]));
    s->event_count -= count;
    return count;
}

bool boat_cargo_recover(BoatCargoSandbox *s)
{
    BoatCargo *c = &s->cargo;
    if (!s->has_crate || c->state == BOAT_CARGO_HANGING || c->state == BOAT_CARGO_SECURED)
        return false;
    *c = (BoatCargo) { .state = BOAT_CARGO_PAD,
        .position = boat_cargo_site_point(&s->cranes[s->source], (BoatVec3) { -5, 1.4f, 0 }),
        .pad = (unsigned char)s->source,
        .delivered = c->delivered,
        .receivers = c->receivers,
        .support = { BOAT_CARGO_SUPPORT_PAD, (unsigned char)s->source, { 0 } },
        .load = c->load };
    event(s, BOAT_CARGO_EVENT_RESET, s->source);
    return true;
}

bool boat_cargo_supply_ready(const BoatCargoSandbox *s)
{
    const BoatCargo *c = &s->cargo;
    return s->has_crate && c->delivered
        && (c->state == BOAT_CARGO_PAD || c->state == BOAT_CARGO_FLOATING);
}

bool boat_cargo_parcel_give(BoatCargoSandbox *s, unsigned site)
{
    if (!s || site >= s->crane_count || s->cranes[site].hidden || !s->moored || s->active != site
        || s->parcel.carried || (s->has_crate && s->cargo.state == BOAT_CARGO_SECURED))
        return false;
    s->parcel.carried = true;
    s->parcel.origin = site;
    s->parcel.load += 1;
    return true;
}

bool boat_cargo_parcel_clear(BoatCargoSandbox *s, unsigned site)
{
    if (!s || site >= s->crane_count || s->cranes[site].hidden || !s->moored || s->active != site
        || !s->parcel.carried)
        return false;
    s->parcel.carried = false;
    return true;
}

bool boat_cargo_supply(BoatCargoSandbox *s, unsigned site)
{
    if (site >= s->crane_count || s->cranes[site].hidden
        || s->cranes[site].preset != BOAT_SCENE_WORK_SERVICE_PLATFORM
        || !boat_cargo_supply_ready(s))
        return false;
    s->source = site;
    s->cargo = (BoatCargo) { .state = BOAT_CARGO_PAD,
        .position = boat_cargo_site_point(&s->cranes[site], (BoatVec3) { -5, 1.4f, 0 }),
        .pad = (unsigned char)site,
        .support = { BOAT_CARGO_SUPPORT_PAD, (unsigned char)site, { 0 } },
        .load = s->cargo.load + 1 };
    return true;
}

void boat_cargo_snapshot(const BoatCargoSandbox *s, const Boat *boat, BoatCargoSnapshot *out)
{
    *out = (BoatCargoSnapshot) { 0 };
    out->crane_count = s->crane_count;
    out->active = s->active;
    for (unsigned i = 0; i < s->crane_count && i < BOAT_SCENE_WORK_SITES; ++i)
        out->built[i] = !s->cranes[i].hidden;
    BoatCargoSupport support = s->cargo.support;
    if (s->cargo.state == BOAT_CARGO_FLOATING)
        support = (BoatCargoSupport) { BOAT_CARGO_SUPPORT_PAD, (unsigned char)s->source, { 0 } };
    bool shed = boat->motion_state == BOAT_CAPSIZED || boat_pose_up(boat) < .5f;
    if (shed && support.kind == BOAT_CARGO_SUPPORT_DECK)
        support = (BoatCargoSupport) { BOAT_CARGO_SUPPORT_PAD, (unsigned char)s->source, { 0 } };
    out->load_count = 1;
    out->loads[0] = (BoatCargoLoadSnapshot) { .load = s->cargo.load,
        .source = s->source,
        .delivered = s->cargo.delivered,
        .receivers = s->cargo.receivers,
        .support = support };
    bool resting = s->moored || s->mooring || boat->motion_state == BOAT_CAPSIZED
        || boat_pose_up(boat) < .75f;
    if (s->active < s->crane_count && resting) {
        out->moored = true;
        out->position = boat_cargo_berth(&s->cranes[s->active]);
        out->heading = s->cranes[s->active].heading;
    } else {
        out->moored = false;
        out->position = boat->position;
        out->heading = boat->heading;
    }
}

static bool finite3(BoatVec3 v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

bool boat_cargo_restore(BoatCargoSandbox *s, unsigned workboat, const BoatSceneWorkSite *sites,
    unsigned count, const BoatCargoSnapshot *snap, Boat *boat)
{
    return boat_cargo_restore_boat(s, boat_cargo_workboat(workboat), sites, count, snap, boat);
}

bool boat_cargo_restore_boat(BoatCargoSandbox *s, const BoatCargoWorkboat *workboat,
    const BoatSceneWorkSite *sites, unsigned count, const BoatCargoSnapshot *snap, Boat *boat)
{
    if (!s || !sites || !snap || !boat || count < 1 || count > BOAT_SCENE_WORK_SITES
        || snap->crane_count != count || snap->load_count != 1)
        return false;
    const BoatCargoLoadSnapshot *load = &snap->loads[0];
    if (snap->active >= count || load->source >= count || !snap->built[snap->active]
        || !snap->built[load->source])
        return false;
    for (unsigned i = 0; i < count; ++i)
        if (!sites[i].hidden && !snap->built[i])
            return false;
    if (load->load < 1 || ((unsigned)load->receivers >> count))
        return false;
    for (unsigned i = 0; i < count; ++i)
        if ((load->receivers & (1u << i))
            && (!snap->built[i] || sites[i].preset != BOAT_SCENE_WORK_RECEIVING_PLATFORM))
            return false;
    if (load->delivered != (load->receivers != 0))
        return false;
    const BoatCargoWorkboat *wb = workboat ? workboat : boat_cargo_workboat(0);
    if (load->support.kind == BOAT_CARGO_SUPPORT_PAD) {
        if (load->support.pad >= count || !snap->built[load->support.pad])
            return false;
    } else if (load->support.kind == BOAT_CARGO_SUPPORT_DECK) {
        BoatVec3 p = load->support.deck_local;
        if (!wb->has_deck || !finite3(p) || fabsf(p.x) > wb->deck_x - BOAT_CARGO_HALF
            || fabsf(p.z) > wb->deck_z - BOAT_CARGO_HALF)
            return false;
    } else
        return false;
    if (!isfinite(snap->heading)
        || (!snap->moored && (!isfinite(snap->position.x) || !isfinite(snap->position.y))))
        return false;
    BoatSceneWorkSite local[BOAT_SCENE_WORK_SITES];
    memcpy(local, sites, count * sizeof(local[0]));
    BoatCargoSandbox tmp;
    if (!boat_cargo_reset_sites_boat(&tmp, wb, local, count))
        return false;
    for (unsigned i = 0; i < count; ++i)
        tmp.cranes[i].hidden = !snap->built[i];
    tmp.active = snap->active;
    tmp.source = load->source;
    tmp.moored = snap->moored;
    tmp.mooring = false;
    Boat resumable = { 0 };
    if (snap->moored) {
        resumable.position = boat_cargo_berth(&tmp.cranes[snap->active]);
        resumable.heading = tmp.cranes[snap->active].heading;
    } else {
        resumable.position = snap->position;
        resumable.heading = snap->heading;
    }
    BoatCargo cargo = { .load = load->load,
        .delivered = load->delivered,
        .receivers = load->receivers,
        .support = load->support };
    if (load->support.kind == BOAT_CARGO_SUPPORT_PAD) {
        cargo.state = BOAT_CARGO_PAD;
        cargo.pad = load->support.pad;
        cargo.position = boat_cargo_site_point(&tmp.cranes[cargo.pad], (BoatVec3) { -5, 1.4f, 0 });
    } else {
        cargo.state = BOAT_CARGO_SECURED;
        cargo.deck_local = load->support.deck_local;
        cargo.position = boat_pose_attachment(&resumable, cargo.deck_local);
        cargo.rotation = boat_pose_hull(&resumable).rotation;
    }
    tmp.cargo = cargo;
    *s = tmp;
    *boat = resumable;
    return true;
}

BoatVec3 boat_cargo_site_direction(const BoatCargoCrane *c, BoatVec3 v)
{
    // Boat heading's renderer rotation, boat_mat4_rotate_y(heading); heading zero is exact.
    float cs = cosf(c->heading), sn = sinf(c->heading);
    return (BoatVec3) { cs * v.x + sn * v.z, v.y, cs * v.z - sn * v.x };
}

BoatVec3 boat_cargo_deck_aim_point(int aim)
{
    return (BoatVec3) { aim == 2 ? .65f : -.65f, BOAT_CARGO_DECK_Y, .65f };
}

BoatVec3 boat_cargo_site_point(const BoatCargoCrane *c, BoatVec3 local)
{
    return boat_vec3_add(c->origin, boat_cargo_site_direction(c, local));
}

BoatVec3 boat_cargo_site_local(const BoatCargoCrane *c, BoatVec3 p)
{
    BoatVec3 d = boat_vec3_sub(p, c->origin);
    float cs = cosf(c->heading), sn = sinf(c->heading);
    return (BoatVec3) { cs * d.x - sn * d.z, d.y, cs * d.z + sn * d.x };
}

BoatVec2 boat_cargo_berth(const BoatCargoCrane *c)
{
    return (BoatVec2) { -c->origin.x, c->origin.z };
}

static BoatCargoCrane site_frame(const BoatSceneWorkSite *site)
{
    return (BoatCargoCrane) { .origin = { -site->x, 0, site->z }, .heading = site->heading };
}

// The layout's survey envelope in the site frame, with simulation x (-renderer X) relative to
// the berth.
#define SITE_MIN_X -3
#define SITE_MAX_X 11
#define SITE_MIN_Z -5
#define SITE_MAX_Z 12

static BoatVec2 site_sim(const BoatCargoCrane *frame, float x, float z)
{
    BoatVec3 p = boat_cargo_site_point(frame, (BoatVec3) { -x, 0, z });
    return (BoatVec2) { -p.x, p.z };
}

bool boat_cargo_site_clear(const BoatMap *map, const BoatSceneDefinition *scene, BoatWater water,
    const BoatSceneWorkSite *site)
{
    BoatCargoCrane frame = site_frame(site);
    for (int z = SITE_MIN_Z; z <= SITE_MAX_Z; ++z)
        for (int x = SITE_MIN_X; x <= SITE_MAX_X; ++x) {
            BoatVec2 q = site_sim(&frame, (float)x, (float)z), normal;
            if (!boat_map_water(map, q, 1)
                || waterfront_harbor_contact_height_scene(scene, q, 1, -1, 9, water, 0, &normal))
                return false;
        }
    double period = 0;
    for (int i = 0; i < WATERFRONT_TRAFFIC_ALL; ++i)
        period = fmax(period, waterfront_traffic_period(i));
    for (unsigned i = 0; scene && scene->traffic_present && i < scene->traffic.actor_count; ++i)
        period = fmax(period, waterfront_traffic_period_routes(&scene->traffic, (int)i));
    for (double now = 0; now <= period; now += .25) {
        WaterfrontTrafficContact contact;
        if (waterfront_traffic_contact_height_scene(scene, site_sim(&frame, 2, 2), site->heading,
                12, 12, 10, -1, 9, water, now, &contact))
            return false;
    }
    return true;
}

// Separating axes of two turned envelope rectangles, in renderer X/Z.
bool boat_cargo_sites_apart(const BoatSceneWorkSite *a, const BoatSceneWorkSite *b)
{
    const BoatSceneWorkSite *site[2] = { a, b };
    BoatVec2 centre[2], axis[2][2];
    float half[2] = { (SITE_MAX_X - SITE_MIN_X) * .5f, (SITE_MAX_Z - SITE_MIN_Z) * .5f };
    for (int i = 0; i < 2; ++i) {
        BoatCargoCrane frame = site_frame(site[i]);
        BoatVec3 p = boat_cargo_site_point(&frame,
            (BoatVec3) { -(SITE_MIN_X + SITE_MAX_X) * .5f, 0, (SITE_MIN_Z + SITE_MAX_Z) * .5f });
        BoatVec3 u = boat_cargo_site_direction(&frame, (BoatVec3) { 1, 0, 0 });
        BoatVec3 v = boat_cargo_site_direction(&frame, (BoatVec3) { 0, 0, 1 });
        centre[i] = (BoatVec2) { p.x, p.z };
        axis[i][0] = (BoatVec2) { u.x, u.z };
        axis[i][1] = (BoatVec2) { v.x, v.z };
    }
    BoatVec2 d = boat_vec2_sub(centre[1], centre[0]);
    for (int i = 0; i < 4; ++i) {
        BoatVec2 n = axis[i / 2][i % 2];
        float reach = 0;
        for (int j = 0; j < 2; ++j)
            for (int k = 0; k < 2; ++k)
                reach += half[k] * fabsf(boat_vec2_dot(axis[j][k], n));
        if (fabsf(boat_vec2_dot(d, n)) > reach)
            return true;
    }
    return false;
}

static bool near_frame(const BoatCargoCrane *frame, BoatVec3 point, float margin)
{
    BoatVec3 local = boat_cargo_site_local(frame, point);
    return -local.x > SITE_MIN_X - margin && -local.x < SITE_MAX_X + margin
        && local.z > SITE_MIN_Z - margin && local.z < SITE_MAX_Z + margin;
}

bool boat_cargo_site_near(const BoatSceneWorkSite *site, BoatVec2 point, float margin)
{
    BoatCargoCrane frame = site_frame(site);
    return near_frame(&frame, (BoatVec3) { -point.x, 0, point.y }, margin);
}

bool boat_cargo_site_occupied(const BoatCargoSandbox *s, unsigned site, const Boat *boat)
{
    // The workboat's hull reaches about 3 m from its centre; the crate is one bounded body.
    const BoatCargoCrane *c = &s->cranes[site];
    return near_frame(c, (BoatVec3) { -boat->position.x, 0, boat->position.y }, 3)
        || near_frame(c, s->cargo.position, 1);
}

bool boat_cargo_site_enable(BoatCargoSandbox *s, unsigned site, const Boat *boat)
{
    if (site >= s->crane_count || !s->cranes[site].hidden
        || boat_cargo_site_occupied(s, site, boat))
        return false;
    s->cranes[site].hidden = false;
    return true;
}

BoatVec3 boat_cargo_tip(const BoatCargoCrane *c)
{
    // Grouped as origin + base + arm so heading zero repeats the S0 rounding exactly.
    return boat_vec3_add(boat_cargo_site_point(c, crane_base),
        boat_cargo_site_direction(
            c, (BoatVec3) { sinf(c->angle) * c->reach, 0, cosf(c->angle) * c->reach }));
}

BoatVec3 boat_cargo_hook(const BoatCargoSandbox *s)
{
    if (s->cargo.state == BOAT_CARGO_HANGING)
        return boat_vec3_add(s->cargo.position, (BoatVec3) { 0, BOAT_CARGO_HALF, 0 });
    const BoatCargoCrane *c = &s->cranes[s->active];
    return boat_vec3_sub(boat_cargo_tip(c), (BoatVec3) { 0, c->rope, 0 });
}

void boat_cargo_motor(BoatCargoCrane *c, float slew, float reach, float hoist)
{
    c->angle = remainderf(c->angle + boat_clamp(slew, -1, 1) * .55f * BOAT_STEP, 2 * BOAT_PI);
    c->reach = boat_clamp(c->reach + boat_clamp(reach, -1, 1) * 1.5f * BOAT_STEP, 2, 7);
    c->rope = boat_clamp(c->rope - boat_clamp(hoist, -1, 1) * 1.3f * BOAT_STEP, .7f, 5.2f);
}

bool boat_cargo_hook_toggle(BoatCargoSandbox *s)
{
    BoatCargo *c = &s->cargo;
    if (!s->has_crate || s->cranes[s->active].preset == BOAT_SCENE_WORK_QUAY)
        return false;
    if (c->state == BOAT_CARGO_HANGING) {
        c->state = c->deck_contact ? BOAT_CARGO_LOOSE : BOAT_CARGO_FLOATING;
        c->settled = 0;
        return true;
    }
    if (!s->moored || c->state == BOAT_CARGO_SECURED)
        return false;
    BoatVec3 top = boat_vec3_add(c->position, (BoatVec3) { 0, BOAT_CARGO_HALF, 0 });
    float distance = boat_vec3_dist(top, boat_cargo_hook(s));
    if (distance > 1.25f)
        return false;
    // Preserve position/velocity; no teleport or initial constraint impulse.
    BoatCargoCrane *crane = &s->cranes[s->active];
    crane->rope = boat_clamp(boat_vec3_dist(boat_cargo_tip(crane), top), .7f, 5.2f);
    c->state = BOAT_CARGO_HANGING;
    c->settled = 0;
    return true;
}

static bool deck_inside(const BoatCargoWorkboat *wb, BoatVec3 p)
{
    return fabsf(p.x) <= wb->deck_x - BOAT_CARGO_HALF && fabsf(p.z) <= wb->deck_z - BOAT_CARGO_HALF;
}

bool boat_cargo_lash_toggle(BoatCargoSandbox *s, const Boat *boat)
{
    BoatCargo *c = &s->cargo;
    if (s->mooring || boat_vec2_len(boat->velocity) > .5f || boat_pose_up(boat) < .9f)
        return false;
    if (c->state == BOAT_CARGO_SECURED) {
        c->velocity = boat_pose_motion(boat, c->deck_local).velocity;
        c->state = BOAT_CARGO_LOOSE;
        c->settled = 0;
        return true;
    }
    // A crate resting across the deck edge is supported but cannot be lashed.
    if (!s->boat.has_deck || c->state != BOAT_CARGO_LOOSE || !c->deck_contact || c->settled < .5f
        || !deck_inside(&s->boat, c->deck_local))
        return false;
    c->state = BOAT_CARGO_SECURED;
    c->support = (BoatCargoSupport) { BOAT_CARGO_SUPPORT_DECK, 0, c->deck_local };
    event(s, BOAT_CARGO_EVENT_SECURED, s->active);
    return true;
}

bool boat_cargo_moor_toggle(BoatCargoSandbox *s, const Boat *boat)
{
    if (s->mooring) {
        s->mooring = false;
        return true;
    }
    if (s->moored) {
        if (s->cargo.state == BOAT_CARGO_HANGING || s->cargo.state == BOAT_CARGO_LOOSE)
            return false;
        s->moored = false;
        return true;
    }
    BoatCargoMoorStatus status = boat_cargo_moor_status(s, boat);
    if (status.reason != BOAT_CARGO_MOOR_READY)
        return false;
    s->active = status.site;
    s->mooring = true;
    return true;
}

BoatCargoMoorStatus boat_cargo_moor_status(const BoatCargoSandbox *s, const Boat *boat)
{
    unsigned site = s->active;
    BoatVec3 hull = { -boat->position.x, 0, boat->position.y };
    if (!s->moored && !s->mooring)
        for (unsigned i = 0; i < s->crane_count; ++i)
            if (!s->cranes[i].hidden
                && (s->cranes[site].hidden
                    || boat_vec3_dist(hull, s->cranes[i].origin)
                        < boat_vec3_dist(hull, s->cranes[site].origin)))
                site = i;
    const BoatCargoCrane *c = &s->cranes[site];
    BoatVec3 local = boat_cargo_site_local(c, hull);
    BoatVec2 offset = { local.x, local.z };
    BoatCargoMoorStatus status = { .offset = offset,
        .distance = boat_vec2_len(offset),
        .speed = boat_vec2_len(boat->velocity),
        .heading_error = -remainderf(boat->heading - c->heading, 2 * BOAT_PI),
        .site = site };
    if (boat_pose_up(boat) < .75f || boat->motion_state == BOAT_CAPSIZED)
        status.reason = BOAT_CARGO_MOOR_UPRIGHT;
    else if (offset.x < s->boat.berth_left || offset.x > s->boat.berth_right
        || offset.y < s->boat.berth_front || offset.y > s->boat.berth_back)
        status.reason = BOAT_CARGO_MOOR_DISTANCE;
    else if (fabsf(status.heading_error) > BOAT_CARGO_MOOR_ANGLE)
        status.reason = BOAT_CARGO_MOOR_HEADING;
    else if (status.speed > BOAT_CARGO_MOOR_SPEED)
        status.reason = BOAT_CARGO_MOOR_FAST;
    return status;
}

void boat_cargo_brake(Boat *boat)
{
    boat->throttle = 0;
    boat->velocity = boat_vec2_move_towards(boat->velocity, (BoatVec2) { 0 }, 2 * BOAT_STEP);
}

void boat_cargo_moor_step(BoatCargoSandbox *s, Boat *boat)
{
    if (!s->mooring)
        return;
    if (boat_pose_up(boat) < .75f || boat->motion_state == BOAT_CAPSIZED) {
        s->mooring = false;
        return;
    }
    const BoatCargoCrane *c = &s->cranes[s->active];
    BoatVec2 berth = boat_cargo_berth(c);
    BoatVec2 previous = boat->position;
    float previous_heading = boat->heading;
    boat->position = boat_vec2_move_towards(boat->position, berth, 1.5f * BOAT_STEP);
    boat->heading += boat_clamp(
        -remainderf(boat->heading - c->heading, 2 * BOAT_PI), -.6f * BOAT_STEP, .6f * BOAT_STEP);
    boat->heading = remainderf(boat->heading, 2 * BOAT_PI);
    boat->velocity = boat_vec2_scale(boat_vec2_sub(boat->position, previous), 1 / BOAT_STEP);
    boat->yaw_velocity = remainderf(boat->heading - previous_heading, 2 * BOAT_PI) / BOAT_STEP;
    boat->throttle = boat->engine_response = 0;
    boat->wheel = boat->engine_angle = 0;
    if (boat_vec2_dist(boat->position, berth) < .0001f
        && fabsf(remainderf(boat->heading - c->heading, 2 * BOAT_PI)) < .0001f) {
        boat->position = berth;
        boat->heading = c->heading;
        boat->velocity = (BoatVec2) { 0 };
        boat->yaw_velocity = 0;
        s->mooring = false;
        s->moored = true;
    }
}

static void hull_box(const BoatCargoWorkboat *wb, float *dx, float *dy, float *dz)
{
    if (wb->has_deck) {
        *dx = wb->deck_x;
        *dy = wb->deck_y;
        *dz = wb->deck_z;
    } else {
        *dx = wb->hull.half_beam;
        *dy = wb->visual.freeboard > 0 ? wb->visual.freeboard * .75f : .45f;
        *dz = fminf(wb->hull.bow, wb->hull.stern);
    }
}

BoatCargoShadow boat_cargo_shadow(const BoatCargoSandbox *s, const Boat *boat,
    const BoatWorld *world, double now, BoatCargoSurface surface)
{
    BoatCargoShadow result = { 0 };
    BoatVec3 p = s->cargo.position;
    float level = 0, min_x = p.x - .48f, max_x = p.x + .48f;
    float min_z = p.z - .48f, max_z = p.z + .48f;
    if (surface == BOAT_CARGO_SHADOW_DECK) {
        BoatVec3 normal = boat_vec3_transform((BoatVec3) { 0, 1, 0 }, boat_pose_rotation(boat));
        if (normal.y < .75f)
            return result;
        float dx, dy, dz;
        hull_box(&s->boat, &dx, &dy, &dz);
        BoatVec3 deck = boat_pose_attachment(boat, (BoatVec3) { 0, dy, 0 });
        p.y = deck.y - (normal.x * (p.x - deck.x) + normal.z * (p.z - deck.z)) / normal.y;
        level = p.y;
        p = boat_vec3_transform(boat_vec3_sub(p, boat_pose_hull(boat).position),
            boat_mat4_transpose(boat_pose_rotation(boat)));
        min_x = fmaxf(p.x - .48f, -dx);
        max_x = fminf(p.x + .48f, dx);
        min_z = fmaxf(p.z - .48f, -dz);
        max_z = fminf(p.z + .48f, dz);
        p.y = dy + .04f;
    } else if (surface == BOAT_CARGO_SHADOW_PAD) {
        // The active crane's pad; clip in its site frame.
        p = boat_cargo_site_local(&s->cranes[s->active], p);
        min_x = fmaxf(p.x - .48f, -6.5f);
        max_x = fminf(p.x + .48f, -3.5f);
        min_z = fmaxf(p.z - .48f, -2);
        max_z = fminf(p.z + .48f, 4);
        level = 1;
        p.y = level + .04f;
    }
    if (max_x <= min_x || max_z <= min_z)
        return result;
    if (surface != BOAT_CARGO_SHADOW_WATER && s->cargo.position.y - BOAT_CARGO_HALF < level - .08f)
        return result;
    result.points[0] = (BoatVec3) { min_x, p.y, min_z };
    result.points[1] = (BoatVec3) { min_x, p.y, max_z };
    result.points[2] = (BoatVec3) { max_x, p.y, max_z };
    result.points[3] = (BoatVec3) { max_x, p.y, min_z };
    for (int i = 0; i < 4; ++i) {
        if (surface == BOAT_CARGO_SHADOW_DECK)
            result.points[i] = boat_pose_attachment(boat, result.points[i]);
        else if (surface == BOAT_CARGO_SHADOW_PAD)
            result.points[i] = boat_cargo_site_point(&s->cranes[s->active], result.points[i]);
        else if (surface == BOAT_CARGO_SHADOW_WATER) {
            result.points[i].y = boat_water_query_borrowed(&world->water,
                                     (BoatVec2) { -result.points[i].x, result.points[i].z }, now)
                                     .height
                + .04f;
            level += (result.points[i].y - .04f) * .25f;
        }
    }
    result.count = 4;
    result.clearance = s->cargo.position.y - BOAT_CARGO_HALF - level;
    return result;
}

static void contact(BoatCargo *c, const Boat *boat, const BoatCargoWorkboat *wb)
{
    c->deck_contact = false;
    float dx, dy, dz;
    hull_box(wb, &dx, &dy, &dz);
    BoatMat4 inverse = boat_mat4_transpose(boat_pose_rotation(boat));
    BoatVec3 centre = boat_pose_attachment(boat, (BoatVec3) { 0 });
    BoatVec3 local = boat_vec3_transform(boat_vec3_sub(c->position, centre), inverse);
    float level = dy + BOAT_CARGO_HALF;
    // The deck (or open hull benches) tops a solid hull box so a crate never sinks through.
    float over_x = dx + BOAT_CARGO_HALF - fabsf(local.x);
    float over_z = dz + BOAT_CARGO_HALF - fabsf(local.z);
    if (boat_pose_up(boat) < .75f || over_x <= 0 || over_z <= 0 || local.y > level + .03f
        || local.y < level - 1.5f)
        return;
    if (fabsf(local.x) > dx || fabsf(local.z) > dz) {
        // Its centre is past the edge: below deck level, the hull's side pushes it out along
        // the shallower overlap and stops it moving inward; it then falls beside the boat.
        if (local.y >= level)
            return;
        BoatVec3 point_velocity = boat_pose_motion(boat, local).velocity;
        BoatVec3 relative
            = boat_vec3_transform(boat_vec3_sub(c->velocity, point_velocity), inverse);
        if (over_x < over_z) {
            local.x += copysignf(over_x, local.x);
            relative.x = local.x > 0 ? fmaxf(relative.x, 0) : fminf(relative.x, 0);
        } else {
            local.z += copysignf(over_z, local.z);
            relative.z = local.z > 0 ? fmaxf(relative.z, 0) : fminf(relative.z, 0);
        }
        c->position = boat_pose_attachment(boat, local);
        c->velocity = boat_vec3_add(
            point_velocity, boat_vec3_transform(relative, boat_pose_rotation(boat)));
        return;
    }
    if (local.y < level - .35f)
        return;
    BoatVec3 point_velocity = boat_pose_motion(boat, local).velocity;
    BoatVec3 relative = boat_vec3_transform(boat_vec3_sub(c->velocity, point_velocity), inverse);
    if (relative.y > .6f)
        return;
    local.y = level;
    c->position = boat_pose_attachment(boat, local);
    // Bounded sliding friction in the support frame, retaining deck-point velocity.
    relative.x *= .93f;
    relative.z *= .93f;
    relative.y = fmaxf(0, -relative.y * .08f);
    c->velocity
        = boat_vec3_add(point_velocity, boat_vec3_transform(relative, boat_pose_rotation(boat)));
    c->deck_local = local;
    c->deck_contact = true;
    c->rotation = boat_pose_hull(boat).rotation;
    c->settled = boat_vec3_len(relative) < .18f ? c->settled + BOAT_STEP : 0;
}

void boat_cargo_step(BoatCargoSandbox *s, const Boat *boat, const BoatWorld *world, double now)
{
    if (!s->has_crate)
        return;
    BoatCargo *c = &s->cargo;
    if (c->state == BOAT_CARGO_SECURED) {
        c->position = boat_pose_attachment(boat, c->deck_local);
        c->velocity = boat_pose_motion(boat, c->deck_local).velocity;
        c->rotation = boat_pose_hull(boat).rotation;
        c->support = (BoatCargoSupport) { BOAT_CARGO_SUPPORT_DECK, 0, c->deck_local };
        // An inverted boat cannot keep its cargo; recovery always remains available.
        if (boat_pose_up(boat) < .5f) {
            c->state = BOAT_CARGO_FLOATING;
            c->settled = 0;
            c->deck_contact = false;
        }
        return;
    }
    BoatVec3 old = c->position;
    c->velocity.y -= 9.81f * BOAT_STEP;
    c->velocity = boat_vec3_scale(c->velocity, .999f);
    c->position = boat_vec3_add(old, boat_vec3_scale(c->velocity, BOAT_STEP));
    if (c->state == BOAT_CARGO_HANGING) {
        const BoatCargoCrane *crane = &s->cranes[s->active];
        BoatVec3 anchor
            = boat_vec3_sub(boat_cargo_tip(crane), (BoatVec3) { 0, BOAT_CARGO_HALF, 0 });
        // Unilateral cable: a supported load may slacken the rope. Four fixed projections.
        for (int iteration = 0; iteration < 4; ++iteration) {
            BoatVec3 delta = boat_vec3_sub(c->position, anchor);
            float length = boat_vec3_len(delta);
            if (length > crane->rope) {
                BoatVec3 correction = boat_vec3_scale(delta, crane->rope / length - 1);
                c->position = boat_vec3_add(c->position, correction);
                c->velocity
                    = boat_vec3_add(c->velocity, boat_vec3_scale(correction, 1 / BOAT_STEP));
            }
        }
        // Apply only constraint corrections to velocity. Differencing global positions here
        // amplifies float rounding by 120 and changes sway when the site is translated.
        // Damping keeps sway readable without an endless precision wait.
        c->velocity.x *= .997f;
        c->velocity.z *= .997f;
    }
    contact(c, boat, &s->boat);
    if (!c->deck_contact) {
        c->settled = 0;
        c->rotation = (BoatVec3) { 0 };
    }
    bool pad = false;
    for (unsigned i = 0; i < s->crane_count && !pad; ++i) {
        if (s->cranes[i].hidden)
            continue;
        BoatVec3 local = boat_cargo_site_local(&s->cranes[i], c->position);
        pad = fabsf(local.x + 5) < 1.1f && local.z > -1.6f && local.z < 3.6f;
        if (pad)
            c->pad = (unsigned char)i;
    }
    float floor = pad ? 1.4f
                      : boat_water_query_borrowed(
                            &world->water, (BoatVec2) { -c->position.x, c->position.z }, now)
                            .height
            + .12f;
    bool water = !pad && !c->deck_contact && c->position.y < floor;
    if (!c->deck_contact && c->position.y < floor) {
        c->position.y = floor;
        c->velocity.y = fmaxf(0, -c->velocity.y * .12f);
        c->velocity.x *= .96f;
        c->velocity.z *= .96f;
    }
    if (c->state != BOAT_CARGO_HANGING) {
        c->state = c->deck_contact ? BOAT_CARGO_LOOSE : pad ? BOAT_CARGO_PAD : BOAT_CARGO_FLOATING;
    }
    if (c->state == BOAT_CARGO_PAD)
        c->support = (BoatCargoSupport) { BOAT_CARGO_SUPPORT_PAD, c->pad, { 0 } };
    // A single bounded body; falling/suspended simulation never depends on the camera.
    c->velocity = boat_vec3_clamp_value(c->velocity, 0, 12);
    // S1c events. A delivery commits once per load and receiver after the released load has
    // rested on a receiving pad; a loss is the first water contact after a deck or pad support.
    if (pad || c->deck_contact)
        c->wet = false;
    else if (water && c->state == BOAT_CARGO_FLOATING && !c->wet) {
        c->wet = true;
        event(s, BOAT_CARGO_EVENT_LOST, s->active);
    }
    bool receiving = c->state == BOAT_CARGO_PAD
        && s->cranes[c->pad].preset == BOAT_SCENE_WORK_RECEIVING_PLATFORM;
    c->rest = receiving && boat_vec3_len(c->velocity) < .18f ? c->rest + BOAT_STEP : 0;
    if (!(c->receivers & (uint16_t)(1u << c->pad)) && c->rest >= .5f) {
        c->delivered = true;
        c->receivers |= (uint16_t)(1u << c->pad);
        event(s, BOAT_CARGO_EVENT_DELIVERED, c->pad);
    }
    if (c->state == BOAT_CARGO_FLOATING && world->definition->mapped
        && !boat_map_water(&world->resources->map, (BoatVec2) { -c->position.x, c->position.z },
            BOAT_CARGO_HALF + .1f)) {
        // A dropped crate stops at the bank instead of drifting through rendered land.
        // Suspended loads use the surveyed crane envelope, avoiding a second rope constraint.
        c->position.x = old.x;
        c->position.z = old.z;
        c->velocity.x = c->velocity.z = 0;
    }
}

void boat_cargo_load_effect(const BoatCargoSandbox *s, const Boat *before, Boat *boat)
{
    if (s->has_crate && s->cargo.state == BOAT_CARGO_SECURED) {
        // Added mass reduces changes of speed (including braking), preserving empty physics.
        boat->velocity = boat_vec2_lerp(before->velocity, boat->velocity, .68f);
        float trim = boat_clamp(s->cargo.deck_local.z * .035f, -.055f, .055f);
        float heel = boat_clamp(-s->cargo.deck_local.x * .09f, -.075f, .075f);
        // Approximate the existing six supports' angular stiffness, giving a readable 3–4 degree
        // equilibrium at the deck edges. This is authored balance, not a wider buoyancy model.
        boat->pitch_velocity += (trim * 45 - boat->pitch_velocity * .6f) * BOAT_STEP;
        boat->roll_velocity += (heel * 60 - boat->roll_velocity * .6f) * BOAT_STEP;
        return;
    }
    if (s->parcel.carried && !s->boat.has_deck) {
        // A parcel on a small skiff adds a modest, tangible touch of weight and bow trim.
        boat->velocity = boat_vec2_lerp(before->velocity, boat->velocity, .93f);
        boat->pitch_velocity += (-.018f * 30 - boat->pitch_velocity * .4f) * BOAT_STEP;
    }
}
