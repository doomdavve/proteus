#include "plugins/boat_plugin_wire.h"

#include "plugins/boat_plugin.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A bounded byte writer/reader. Nothing here trusts the reader's input.
typedef struct {
    unsigned char *bytes;
    size_t capacity, size, at;
    bool reading, ok;
} Wire;

static uint64_t integer(Wire *w, uint64_t v, unsigned n)
{
    unsigned char b[8];
    if (w->reading) {
        if (w->at + n > w->size) {
            w->ok = false;
            return 0;
        }
        memcpy(b, w->bytes + w->at, n);
        w->at += n;
        v = 0;
        for (unsigned i = 0; i < n; ++i)
            v = (v << 8) | b[i];
        return v;
    }
    if (w->bytes) {
        if (w->at + n > w->capacity) {
            w->ok = false;
            return 0;
        }
        for (unsigned i = 0; i < n; ++i)
            b[n - i - 1] = (unsigned char)(v >> (i * 8));
        memcpy(w->bytes + w->at, b, n);
    }
    w->at += n;
    return v;
}

static double number(Wire *w, double v)
{
    uint64_t bits;
    _Static_assert(sizeof(v) == sizeof(bits), "wire requires binary64 doubles");
    memcpy(&bits, &v, sizeof(bits));
    bits = integer(w, bits, 8);
    memcpy(&v, &bits, sizeof(v));
    if (!isfinite(v))
        w->ok = false;
    return v;
}

static void string(Wire *w, char *s, size_t capacity)
{
    size_t n = (size_t)integer(w, w->reading ? 0 : strlen(s), 4);
    if (n >= capacity) {
        w->ok = false;
        return;
    }
    if (w->reading) {
        if (w->at + n > w->size || memchr(w->bytes + w->at, 0, n)) {
            w->ok = false;
            return;
        }
        memcpy(s, w->bytes + w->at, n);
        w->at += n;
        s[n] = 0;
    } else if (w->bytes) {
        if (w->at + n > w->capacity) {
            w->ok = false;
            return;
        }
        memcpy(w->bytes + w->at, s, n);
        w->at += n;
    } else
        w->at += n;
}

// M3: a bounded open path travels after the actor's shared fields. The count is 1..4 and each
// piece names its kind before the dwell/duration ticks and the shape's binary64 fields, so an
// unknown kind can never be mistaken for another shape's payload.
static void open_path_wire(Wire *w, BoatRoutePath *path)
{
    path->count = (unsigned)integer(w, path->count, 1);
    if (path->count < 1 || path->count > BOAT_ROUTE_PATH_WIRE_PIECES) {
        w->ok = false;
        return;
    }
    unsigned loop = (unsigned)integer(w, path->loop ? 1 : 0, 1);
    if (loop > 1) {
        w->ok = false;
        return;
    }
    path->loop = loop != 0;
    for (unsigned i = 0; i < path->count; ++i) {
        BoatRoutePathPiece *p = &path->pieces[i];
        p->kind = (BoatRoutePathKind)integer(w, p->kind, 1);
        if (p->kind != BOAT_ROUTE_PATH_LINE && p->kind != BOAT_ROUTE_PATH_ARC) {
            w->ok = false;
            return;
        }
        p->dwell_ticks = integer(w, p->dwell_ticks, 8);
        if (p->kind == BOAT_ROUTE_PATH_LINE) {
            BoatRouteLeg *l = &p->shape.line;
            l->duration_ticks = integer(w, l->duration_ticks, 8);
            l->start_x = number(w, l->start_x);
            l->start_z = number(w, l->start_z);
            l->end_x = number(w, l->end_x);
            l->end_z = number(w, l->end_z);
            l->tick_seconds = number(w, l->tick_seconds);
            l->max_speed = number(w, l->max_speed);
            l->max_acceleration = number(w, l->max_acceleration);
        } else {
            BoatRouteArc *a = &p->shape.arc;
            a->duration_ticks = integer(w, a->duration_ticks, 8);
            a->centre_x = number(w, a->centre_x);
            a->centre_z = number(w, a->centre_z);
            a->radius = number(w, a->radius);
            a->start_angle = number(w, a->start_angle);
            a->sweep = number(w, a->sweep);
            a->tick_seconds = number(w, a->tick_seconds);
            a->max_speed = number(w, a->max_speed);
            a->max_acceleration = number(w, a->max_acceleration);
        }
        if (!w->ok)
            return;
    }
}

static void traffic_wire(Wire *w, WaterfrontRouteDefinition *routes)
{
    routes->actor_count = (unsigned)integer(w, routes->actor_count, 4);
    if (routes->actor_count > WATERFRONT_ROUTE_ACTORS) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < routes->actor_count; ++i) {
        WaterfrontRouteActor *a = &routes->actors[i];
        string(w, a->id, sizeof(a->id));
        a->shape = (unsigned char)integer(w, a->shape, 1);
        a->recipe = (unsigned char)integer(w, a->recipe, 1);
        a->retain = (unsigned char)integer(w, a->retain, 1);
        if (a->retain != 0xff && a->retain > WATERFRONT_ROUTE_ACTORS)
            w->ok = false;
        unsigned bridge = (unsigned)integer(w, a->bridge ? 1u : 0u, 1);
        // OPEN_LEG is internal only and owns no wire bytes yet; decode and encode both reject it
        // so a round trip cannot silently drop the leg fields. OPEN_PATH is encoded below.
        if (bridge > 1 || a->shape >= WATERFRONT_ROUTE_SHAPES
            || a->shape == WATERFRONT_ROUTE_OPEN_LEG || a->recipe >= WATERFRONT_CRAFT_RECIPES)
            w->ok = false;
        a->bridge = bridge != 0;
        a->speed = (float)number(w, a->speed);
        a->accel = (float)number(w, a->accel);
        a->phase = (float)number(w, a->phase);
        a->period = number(w, a->period);
        a->point_count = (unsigned)integer(w, a->point_count, 4);
        a->stop_count = (unsigned)integer(w, a->stop_count, 4);
        if (a->point_count > WATERFRONT_ROUTE_POINT_CAPACITY
            || a->stop_count > WATERFRONT_ROUTE_STOPS) {
            w->ok = false;
            return;
        }
        for (unsigned p = 0; p < a->point_count; ++p) {
            a->points[p].x = (float)number(w, a->points[p].x);
            a->points[p].z = (float)number(w, a->points[p].z);
            a->points[p].radius = (float)number(w, a->points[p].radius);
        }
        for (unsigned k = 0; k < a->stop_count; ++k) {
            string(w, a->stops[k].id, sizeof(a->stops[k].id));
            a->stops[k].segment = (unsigned char)integer(w, a->stops[k].segment, 1);
            a->stops[k].dwell = (float)number(w, a->stops[k].dwell);
        }
        a->origin_x = (float)number(w, a->origin_x);
        a->origin_z = (float)number(w, a->origin_z);
        a->long_radius = (float)number(w, a->long_radius);
        a->short_radius = (float)number(w, a->short_radius);
        a->start_distance = (float)number(w, a->start_distance);
        a->turn_radius = (float)number(w, a->turn_radius);
        if (a->shape == WATERFRONT_ROUTE_OPEN_PATH)
            open_path_wire(w, &a->open_path);
    }
}

static void flock_wire(Wire *w, WaterfrontFlockDefinition *flocks)
{
    flocks->flock_count = (unsigned)integer(w, flocks->flock_count, 4);
    if (flocks->flock_count > WATERFRONT_FLOCKS) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < flocks->flock_count; ++i) {
        WaterfrontFlock *f = &flocks->flocks[i];
        string(w, f->id, sizeof(f->id));
        f->recipe = (unsigned char)integer(w, f->recipe, 1);
        if (f->recipe >= WATERFRONT_FLOCK_RECIPES)
            w->ok = false;
        f->x = (float)number(w, f->x);
        f->z = (float)number(w, f->z);
        f->count = (unsigned)integer(w, f->count, 4);
        f->seed = (unsigned)integer(w, f->seed, 4);
        f->phase = (float)number(w, f->phase);
        f->radius = (float)number(w, f->radius);
        f->height = (float)number(w, f->height);
        f->rate = (float)number(w, f->rate);
        unsigned follow = (unsigned)integer(w, (unsigned)(f->follow_actor + 1), 1);
        if (follow > WATERFRONT_ROUTE_ACTORS)
            w->ok = false;
        else
            f->follow_actor = (int)follow - 1;
        if (f->count > WATERFRONT_FLOCK_BIRDS)
            w->ok = false;
        unsigned implicit = (unsigned)integer(w, f->implicit_cues ? 1u : 0u, 1);
        if (implicit > 1)
            w->ok = false;
        f->implicit_cues = implicit != 0;
        f->cue_count = (unsigned)integer(w, f->cue_count, 4);
        if (f->cue_count > WATERFRONT_FLOCK_CUES) {
            w->ok = false;
            return;
        }
        for (unsigned c = 0; c < f->cue_count; ++c) {
            WaterfrontFlockCue *cue = &f->cues[c];
            cue->start_tick = (unsigned)integer(w, cue->start_tick, 4);
            cue->end_tick = (unsigned)integer(w, cue->end_tick, 4);
            cue->fade_ticks = (unsigned)integer(w, cue->fade_ticks, 4);
            cue->kind = (unsigned char)integer(w, cue->kind, 1);
            if (cue->kind >= WATERFRONT_FLOCK_CUE_KINDS)
                w->ok = false;
            cue->amplitude = (float)number(w, cue->amplitude);
        }
    }
}

static void appearance_wire(Wire *w, BoatSceneAppearance *a)
{
    a->length = (float)number(w, a->length);
    a->beam = (float)number(w, a->beam);
    a->mast_height = (float)number(w, a->mast_height);
    BoatColor *colors[] = { &a->hull, &a->deck, &a->trim };
    for (unsigned c = 0; c < 3; ++c) {
        colors[c]->r = (unsigned char)integer(w, colors[c]->r, 1);
        colors[c]->g = (unsigned char)integer(w, colors[c]->g, 1);
        colors[c]->b = (unsigned char)integer(w, colors[c]->b, 1);
        colors[c]->a = (unsigned char)integer(w, colors[c]->a, 1);
    }
    string(w, a->name, sizeof(a->name));
}

static void service_wire(Wire *w, BoatSceneDefinition *s);

// M4: vessels and services, after the marina lists and before traffic (which holds their routes).
static void service_wire(Wire *w, BoatSceneDefinition *s)
{
    s->vessel_count = (unsigned)integer(w, s->vessel_count, 1);
    s->service_count = (unsigned)integer(w, s->service_count, 1);
    if (s->vessel_count > BOAT_SCENE_VESSELS || s->service_count > BOAT_SCENE_SERVICES) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < s->vessel_count; ++i) {
        BoatSceneVessel *v = &s->vessels[i];
        string(w, v->id, sizeof(v->id));
        v->recipe = (unsigned char)integer(w, v->recipe, 1);
        if (v->recipe >= BOAT_SCENE_BERTH_RECIPES)
            w->ok = false;
        appearance_wire(w, &v->appearance);
        if (w->reading) {
            BoatSceneBerth hull = { .recipe = v->recipe, .appearance = v->appearance };
            boat_scene_berth_canonicalize(&hull);
            v->appearance = hull.appearance;
        }
    }
    for (unsigned i = 0; i < s->service_count; ++i) {
        BoatSceneService *v = &s->services[i];
        string(w, v->id, sizeof(v->id));
        string(w, v->vessel, sizeof(v->vessel));
        string(w, v->berth, sizeof(v->berth));
        string(w, v->route, sizeof(v->route));
        v->kind = (unsigned char)integer(w, v->kind, 1);
        if (v->kind >= BOAT_SERVICE_KINDS)
            w->ok = false;
        v->dock_piece = (unsigned)integer(w, v->dock_piece, 1);
        v->start_tick = (uint32_t)integer(w, v->start_tick, 4);
        v->repeat_ticks = (uint32_t)integer(w, v->repeat_ticks, 4);
        v->runs = (unsigned)integer(w, v->runs, 2);
        v->later_count = (unsigned)integer(w, v->later_count, 1);
        if (v->runs > BOAT_SERVICE_MAX_RUNS || v->later_count > BOAT_SERVICE_MAX_STOPS - 1) {
            w->ok = false;
            return;
        }
        for (unsigned k = 0; k < v->later_count; ++k) {
            string(w, v->later[k].berth, sizeof(v->later[k].berth));
            v->later[k].dock_piece = (unsigned)integer(w, v->later[k].dock_piece, 1);
        }
    }
}

static void work_boat_wire(Wire *w, BoatSceneWorkBoat *b)
{
    string(w, b->id, sizeof(b->id));
    b->model = (unsigned char)integer(w, b->model, 1);
    if (b->model >= BOAT_SCENE_WORK_MODELS)
        w->ok = false;
    b->length = (float)number(w, b->length);
    b->beam = (float)number(w, b->beam);
    unsigned engines = (unsigned)integer(w, (unsigned)(b->engines + 1), 1);
    if (engines > 3)
        w->ok = false;
    b->engines = (signed char)((int)engines - 1);
    b->hull_color.r = (unsigned char)integer(w, b->hull_color.r, 1);
    b->hull_color.g = (unsigned char)integer(w, b->hull_color.g, 1);
    b->hull_color.b = (unsigned char)integer(w, b->hull_color.b, 1);
    b->hull_color.a = (unsigned char)integer(w, b->hull_color.a, 1);
    b->deck_color.r = (unsigned char)integer(w, b->deck_color.r, 1);
    b->deck_color.g = (unsigned char)integer(w, b->deck_color.g, 1);
    b->deck_color.b = (unsigned char)integer(w, b->deck_color.b, 1);
    b->deck_color.a = (unsigned char)integer(w, b->deck_color.a, 1);
    b->trim_color.r = (unsigned char)integer(w, b->trim_color.r, 1);
    b->trim_color.g = (unsigned char)integer(w, b->trim_color.g, 1);
    b->trim_color.b = (unsigned char)integer(w, b->trim_color.b, 1);
    b->trim_color.a = (unsigned char)integer(w, b->trim_color.a, 1);
    string(w, b->name, sizeof(b->name));
    b->has_deck = integer(w, b->has_deck, 1) != 0;
    if (b->has_deck) {
        b->deck_x = (float)number(w, b->deck_x);
        b->deck_y = (float)number(w, b->deck_y);
        b->deck_z = (float)number(w, b->deck_z);
    }
    b->has_berth = integer(w, b->has_berth, 1) != 0;
    if (b->has_berth) {
        b->berth_left = (float)number(w, b->berth_left);
        b->berth_right = (float)number(w, b->berth_right);
        b->berth_front = (float)number(w, b->berth_front);
        b->berth_back = (float)number(w, b->berth_back);
    }
    b->thrust = (float)number(w, b->thrust);
    b->yaw_inertia = (float)number(w, b->yaw_inertia);
    b->support_fore = (float)number(w, b->support_fore);
    b->support_across = (float)number(w, b->support_across);
    b->pitch_inertia = (float)number(w, b->pitch_inertia);
    b->roll_inertia = (float)number(w, b->roll_inertia);
    b->engine_arm = (float)number(w, b->engine_arm);
    b->drag_linear = (float)number(w, b->drag_linear);
    b->drag_quadratic = (float)number(w, b->drag_quadratic);
    b->planing_mode = (unsigned char)integer(w, b->planing_mode, 1);
    if (b->planing_mode > BOAT_SCENE_PLANING_ENABLED)
        w->ok = false;
    b->planing_enter = (float)number(w, b->planing_enter);
    b->planing_exit = (float)number(w, b->planing_exit);
    b->lateral_grip = (float)number(w, b->lateral_grip);
    b->max_engine_angle = (float)number(w, b->max_engine_angle);
    b->wake_scale = (float)number(w, b->wake_scale);
    b->precision_speed = (float)number(w, b->precision_speed);
    b->response = (float)number(w, b->response);
}

static void scene_wire(Wire *w, BoatSceneDefinition *s)
{
    s->version = (unsigned)integer(w, s->version, 4);
    unsigned flags = (unsigned)integer(w,
        (s->entrance_present ? 1u : 0u) | (s->berths_present ? 2u : 0u)
            | (s->modules_present ? 4u : 0u) | (s->traffic_present ? 8u : 0u)
            | (s->gulls_present ? 16u : 0u) | (s->work_present ? 32u : 0u)
            | (s->services_present ? 64u : 0u),
        1);
    if (flags > 127 || s->version > BOAT_SCENE_VERSION) {
        w->ok = false;
        return;
    }
    s->entrance_present = flags & 1u;
    s->berths_present = flags & 2u;
    s->modules_present = flags & 4u;
    s->traffic_present = flags & 8u;
    s->gulls_present = flags & 16u;
    s->work_present = flags & 32u;
    s->services_present = flags & 64u;
    if (s->entrance_present) {
        s->entrance_x = (float)number(w, s->entrance_x);
        s->entrance_z = (float)number(w, s->entrance_z);
        s->entrance_width = (float)number(w, s->entrance_width);
    }
    s->berth_count = (unsigned)integer(w, s->berth_count, 4);
    s->module_count = (unsigned)integer(w, s->module_count, 4);
    if (s->berth_count > BOAT_SCENE_BERTHS || s->module_count > BOAT_SCENE_MODULES) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < s->berth_count; ++i) {
        BoatSceneBerth *b = &s->berths[i];
        string(w, b->id, sizeof(b->id));
        b->recipe = (unsigned char)integer(w, b->recipe, 1);
        b->mooring = (unsigned char)integer(w, b->mooring, 1);
        b->empty = integer(w, b->empty, 1) != 0;
        if (b->recipe >= BOAT_SCENE_BERTH_RECIPES || b->mooring > BOAT_SCENE_MOORING_PONTOON)
            w->ok = false;
        b->x = (float)number(w, b->x);
        b->z = (float)number(w, b->z);
        b->heading = (float)number(w, b->heading);
        appearance_wire(w, &b->appearance);
        if (w->reading)
            boat_scene_berth_canonicalize(b);
    }
    for (unsigned i = 0; i < s->module_count; ++i) {
        BoatSceneModule *m = &s->modules[i];
        string(w, m->id, sizeof(m->id));
        m->kind = (unsigned char)integer(w, m->kind, 1);
        if (m->kind >= BOAT_SCENE_MODULE_KINDS)
            w->ok = false;
        m->x = (float)number(w, m->x);
        m->z = (float)number(w, m->z);
        m->heading = (float)number(w, m->heading);
        m->length = (float)number(w, m->length);
        m->width = (float)number(w, m->width);
        m->deck_height = (float)number(w, m->deck_height);
        m->anchor_x = (float)number(w, m->anchor_x);
        m->anchor_z = (float)number(w, m->anchor_z);
        string(w, m->attaches, sizeof(m->attaches));
    }
    if (s->services_present)
        service_wire(w, s);
    if (s->traffic_present)
        traffic_wire(w, &s->traffic);
    if (s->gulls_present)
        flock_wire(w, &s->gulls);
    if (s->work_present) {
        s->work_count = (unsigned)integer(w, s->work_count, 1);
        if (s->work_count > BOAT_SCENE_WORK_SITES) {
            w->ok = false;
            return;
        }
        s->work_boat = (unsigned char)integer(w, s->work_boat, 1);
        if (s->work_boat >= BOAT_SCENE_WORKBOATS) {
            w->ok = false;
            return;
        }
        for (unsigned i = 0; i < BOAT_SCENE_NOTICES; ++i) {
            string(w, s->work_notice[i], sizeof(s->work_notice[i]));
            if (s->work_notice[i][0] && !boat_scene_notice_valid(s->work_notice[i]))
                w->ok = false;
        }
        for (unsigned i = 0; i < s->work_count; ++i) {
            BoatSceneWorkSite *site = &s->work[i];
            string(w, site->id, sizeof(site->id));
            site->preset = (unsigned char)integer(w, site->preset, 1);
            site->cargo = (unsigned char)integer(w, site->cargo, 1);
            if (site->preset >= BOAT_SCENE_WORK_PRESETS || site->cargo >= BOAT_SCENE_CARGO_PRESETS)
                w->ok = false;
            site->x = (float)number(w, site->x);
            site->z = (float)number(w, site->z);
            site->heading = (float)number(w, site->heading);
            site->hidden = integer(w, site->hidden, 1);
        }
        s->work_boat_count = (unsigned)integer(w, s->work_boat_count, 1);
        if (s->work_boat_count > BOAT_SCENE_WORK_BOATS) {
            w->ok = false;
            return;
        }
        s->work_boat_start = (unsigned)integer(w, s->work_boat_start, 1);
        if (s->work_boat_count && s->work_boat_start >= s->work_boat_count) {
            w->ok = false;
            return;
        }
        for (unsigned i = 0; i < s->work_boat_count; ++i)
            work_boat_wire(w, &s->work_boats[i]);
    }
}

static void real_wire(Wire *w, float *v)
{
    uint32_t bits;
    memcpy(&bits, v, sizeof(bits));
    bits = (uint32_t)integer(w, bits, 4);
    memcpy(v, &bits, sizeof(bits));
    if (!isfinite(*v))
        w->ok = false;
}

static void rgb_wire(Wire *w, BoatColor *c)
{
    c->r = (unsigned char)integer(w, c->r, 1);
    c->g = (unsigned char)integer(w, c->g, 1);
    c->b = (unsigned char)integer(w, c->b, 1);
    c->a = 255;
}

static void spot_wire(Wire *w, BoatCastSpot *s)
{
    real_wire(w, &s->x);
    real_wire(w, &s->y);
    real_wire(w, &s->z);
    real_wire(w, &s->heading);
}

static void vec3_wire(Wire *w, BoatVec3 *v)
{
    real_wire(w, &v->x);
    real_wire(w, &v->y);
    real_wire(w, &v->z);
}

static void boxes_wire(Wire *w, BoatCastBoxes *b)
{
    b->first = (unsigned short)integer(w, b->first, 2);
    b->count = (unsigned short)integer(w, b->count, 2);
}

static void look_wire(Wire *w, BoatModelSpec *s)
{
    float *const sizes[] = { &s->length, &s->beam, &s->draft, &s->freeboard, &s->bow_width,
        &s->stern_width, &s->cabin_length, &s->cabin_height, &s->cabin_offset, &s->windshield_rake,
        &s->mast_height };
    for (unsigned i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
        real_wire(w, sizes[i]);
    s->engines = (int)integer(w, (uint64_t)s->engines, 1);
    s->work_deck = integer(w, s->work_deck, 1) != 0;
    s->fenders = integer(w, s->fenders, 1) != 0;
    s->passenger_deck = integer(w, s->passenger_deck, 1) != 0;
    rgb_wire(w, &s->hull);
    rgb_wire(w, &s->deck);
    rgb_wire(w, &s->trim);
    string(w, s->name, sizeof(s->name));
}

static void hours_wire(Wire *w, BoatCastHours *h)
{
    h->from = (unsigned char)integer(w, h->from, 1);
    h->to = (unsigned char)integer(w, h->to, 1);
}

static void cast_boat_wire(Wire *w, BoatCastBoat *b)
{
    string(w, b->id, sizeof(b->id));
    look_wire(w, &b->look);
    boxes_wire(w, &b->boxes);
    b->hidden = integer(w, b->hidden, 1) != 0;
    b->sails = integer(w, b->sails, 1) != 0;
    b->berth_count = (unsigned)integer(w, b->berth_count, 1);
    b->route.count = (unsigned)integer(w, b->route.count, 1);
    if (b->berth_count > BOAT_CAST_BERTHS || b->route.count > BOAT_CAST_ROUTE) {
        w->ok = false;
        b->berth_count = b->route.count = 0;
        return;
    }
    for (unsigned i = 0; i < b->berth_count; ++i) {
        string(w, b->berths[i].place, sizeof(b->berths[i].place));
        real_wire(w, &b->berths[i].position.x);
        real_wire(w, &b->berths[i].position.y);
        real_wire(w, &b->berths[i].heading);
        b->berths[i].round = integer(w, b->berths[i].round, 1) != 0;
        if (b->berths[i].round) {
            real_wire(w, &b->berths[i].by.x);
            real_wire(w, &b->berths[i].by.y);
        }
    }
    for (unsigned i = 0; i < b->route.count; ++i) {
        real_wire(w, &b->route.points[i].x);
        real_wire(w, &b->route.points[i].y);
    }
    real_wire(w, &b->route.speed);
    real_wire(w, &b->route.rest);
    real_wire(w, &b->route.hour);
}

// boat_plugin_decode_free validates what comes out.
static void cast_wire(Wire *w, BoatCast *c)
{
    c->person_count = (unsigned)integer(w, c->person_count, 2);
    c->thing_count = (unsigned)integer(w, c->thing_count, 2);
    c->flag_count = (unsigned)integer(w, c->flag_count, 1);
    c->boat_count = (unsigned)integer(w, c->boat_count, 2);
    c->box_count = (unsigned)integer(w, c->box_count, 2);
    if (c->person_count > BOAT_CAST_PEOPLE || c->thing_count > BOAT_CAST_THINGS
        || c->flag_count > BOAT_CAST_FLAGS || c->boat_count > BOAT_CAST_BOATS
        || c->box_count > BOAT_CAST_BOXES) {
        w->ok = false;
        c->person_count = c->thing_count = c->flag_count = c->boat_count = c->box_count = 0;
        return;
    }
    if (w->reading) {
        const BoatCast counts = *c;
        w->ok = w->ok
            && boat_cast_create(c, counts.person_count, counts.thing_count, counts.flag_count,
                counts.boat_count, counts.box_count);
        if (!w->ok)
            return;
        c->person_count = counts.person_count;
        c->thing_count = counts.thing_count;
        c->flag_count = counts.flag_count;
        c->boat_count = counts.boat_count;
        c->box_count = counts.box_count;
    }
    for (unsigned i = 0; i < c->person_count; ++i) {
        BoatCastPerson *p = &c->people[i];
        string(w, p->id, sizeof(p->id));
        string(w, p->place, sizeof(p->place));
        string(w, p->aboard, sizeof(p->aboard));
        real_wire(w, &p->sinks);
        string(w, p->name, sizeof(p->name));
        spot_wire(w, &p->spot);
        const unsigned manner = (unsigned)integer(w, (unsigned)p->manner, 1);
        if (manner >= BOAT_CAST_MANNERS)
            w->ok = false;
        else
            p->manner = (BoatCastManner)manner;
        p->hidden = integer(w, p->hidden, 1) != 0;
        hours_wire(w, &p->hours);
        rgb_wire(w, &p->coat);
        rgb_wire(w, &p->trousers);
        rgb_wire(w, &p->skin);
        real_wire(w, &p->wide);
        real_wire(w, &p->tall);
        real_wire(w, &p->size);
        boxes_wire(w, &p->head);
        boxes_wire(w, &p->body);
        boxes_wire(w, &p->hand);
    }
    for (unsigned i = 0; i < c->thing_count; ++i) {
        BoatCastThing *t = &c->things[i];
        string(w, t->id, sizeof(t->id));
        string(w, t->place, sizeof(t->place));
        string(w, t->aboard, sizeof(t->aboard));
        real_wire(w, &t->sinks);
        spot_wire(w, &t->spot);
        t->hidden = integer(w, t->hidden, 1) != 0;
        hours_wire(w, &t->hours);
        boxes_wire(w, &t->boxes);
        vec3_wire(w, &t->clears.base);
        vec3_wire(w, &t->clears.size);
    }
    for (unsigned i = 0; i < c->flag_count; ++i) {
        BoatCastFlag *f = &c->flags[i];
        string(w, f->place, sizeof(f->place));
        spot_wire(w, &f->spot);
        real_wire(w, &f->tall);
        real_wire(w, &f->size);
        real_wire(w, &f->reach);
        for (int k = 0; k < BOAT_CAST_FLAG_COLORS; ++k)
            rgb_wire(w, &f->colors[k]);
    }
    for (unsigned i = 0; i < c->boat_count; ++i)
        cast_boat_wire(w, &c->boats[i]);
    for (unsigned i = 0; i < c->box_count; ++i) {
        BoatCastBox *b = &c->boxes[i];
        vec3_wire(w, &b->base);
        vec3_wire(w, &b->size);
        real_wire(w, &b->lean);
        rgb_wire(w, &b->color);
        b->glows = integer(w, b->glows, 1) != 0;
    }
}

static void voyage_payload(Wire *w, BoatPluginVoyageData *v)
{
    unsigned flags = (unsigned)integer(w,
        (v->callbacks ? 1u : 0u) | (v->migrates ? 2u : 0u) | (v->has_scene ? 4u : 0u)
            | (v->tour ? 8u : 0u),
        1);
    if (flags > 15) {
        w->ok = false;
        return;
    }
    v->callbacks = flags & 1u;
    v->migrates = flags & 2u;
    v->has_scene = flags & 4u;
    v->tour = flags & 8u;
    if (v->has_scene)
        scene_wire(w, &v->scene);
    v->shelter_count = (unsigned)integer(w, v->shelter_count, 4);
    if (v->shelter_count < 2 || v->shelter_count > BOAT_VOYAGE_SHELTERS) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < v->shelter_count; ++i) {
        BoatPluginShelterData *s = &v->shelters[i];
        string(w, s->id, sizeof(s->id));
        string(w, s->name, sizeof(s->name));
        if (v->tour)
            string(w, s->caption, sizeof(s->caption));
        s->x = number(w, s->x);
        s->z = number(w, s->z);
        s->heading = number(w, s->heading);
        s->radius = number(w, s->radius);
    }
    v->arrival.x = number(w, v->arrival.x);
    v->arrival.z = number(w, v->arrival.z);
    v->arrival.radius = number(w, v->arrival.radius);
    v->arrival.max_speed = number(w, v->arrival.max_speed);
    v->exposure.x = number(w, v->exposure.x);
    v->exposure.z = number(w, v->exposure.z);
    v->exposure.radius = number(w, v->exposure.radius);
    v->exposure.height = number(w, v->exposure.height);
    v->exposure.build = number(w, v->exposure.build);
    v->exposed_fraction = number(w, v->exposed_fraction);
    v->weather_range = number(w, v->weather_range);
}

static void race_payload(Wire *w, BoatPluginRaceData *r)
{
    r->gate_count = (unsigned)integer(w, r->gate_count, 4);
    if (r->gate_count < 1 || r->gate_count > BOAT_RACE_GATES) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < 5; ++i)
        r->start[i] = number(w, r->start[i]);
    for (unsigned g = 0; g < r->gate_count; ++g)
        for (unsigned i = 0; i < 5; ++i)
            r->gates[g][i] = number(w, r->gates[g][i]);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS * 2; ++i)
        (&r->grid[0][0])[i] = number(w, (&r->grid[0][0])[i]);
    for (unsigned i = 0; i < 12; ++i)
        r->source[i] = number(w, r->source[i]);
    for (unsigned i = 0; i < 8; ++i)
        r->storm[i] = number(w, r->storm[i]);
    for (unsigned i = 0; i < 9; ++i)
        r->rules[i] = number(w, r->rules[i]);
    unsigned flags = (unsigned)integer(w, r->has_scene ? 1u : 0u, 1);
    if (flags > 1) {
        w->ok = false;
        return;
    }
    r->has_scene = flags != 0;
    if (r->has_scene)
        scene_wire(w, &r->scene);
}

static void match_payload(Wire *w, BoatPluginMatchData *m)
{
    m->version = number(w, m->version);
    for (unsigned i = 0; i < 9; ++i)
        m->rules[i] = number(w, m->rules[i]);
    for (unsigned i = 0; i < 23; ++i)
        m->combat[i] = number(w, m->combat[i]);
    unsigned flags = (unsigned)integer(w, m->has_scene ? 1u : 0u, 1);
    if (flags > 1) {
        w->ok = false;
        return;
    }
    m->has_scene = flags != 0;
    if (m->has_scene)
        scene_wire(w, &m->scene);
}

static void course_payload(Wire *w, BoatPluginCourseData *c)
{
    for (unsigned i = 0; i < 3; ++i)
        c->start[i] = number(w, c->start[i]);
    c->gate_count = (unsigned)integer(w, c->gate_count, 4);
    if (c->gate_count != BOAT_COURSE_GATES) {
        w->ok = false;
        return;
    }
    for (unsigned g = 0; g < c->gate_count; ++g)
        for (unsigned i = 0; i < 3; ++i)
            c->gates[g][i] = number(w, c->gates[g][i]);
}

static void payload(Wire *w, BoatPluginDecoded *d)
{
    switch (d->kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        voyage_payload(w, &d->voyage);
        break;
    case BOAT_PLUGIN_KIND_RACE:
        race_payload(w, &d->race);
        break;
    case BOAT_PLUGIN_KIND_FREE: {
        d->free.version = number(w, d->free.version);
        unsigned flags = (unsigned)integer(w,
            (d->free.has_scene ? 1u : 0u) | (d->free.callbacks ? 2u : 0u)
                | (d->free.migrates ? 4u : 0u) | (d->free.mark_count ? 8u : 0u)
                | (d->free.boat_count ? 16u : 0u)
                | (d->free.cast.person_count || d->free.cast.thing_count || d->free.cast.flag_count
                            || d->free.cast.boat_count
                        ? 32u
                        : 0u),
            1);
        if (flags > 63) {
            w->ok = false;
            break;
        }
        d->free.has_scene = flags & 1u;
        d->free.callbacks = flags & 2u;
        d->free.migrates = flags & 4u;
        if (d->free.has_scene)
            scene_wire(w, &d->free.scene);
        // P5a marks: a count from 1, then each mark's text and numbers.
        d->free.mark_count = flags & 8u ? (unsigned)integer(w, d->free.mark_count, 1) : 0;
        if ((flags & 8u) && (d->free.mark_count < 1 || d->free.mark_count > BOAT_MARKS_MAX)) {
            w->ok = false;
            break;
        }
        for (unsigned i = 0; i < d->free.mark_count; ++i) {
            string(w, d->free.marks[i].id, sizeof(d->free.marks[i].id));
            string(w, d->free.marks[i].name, sizeof(d->free.marks[i].name));
            d->free.marks[i].x = number(w, d->free.marks[i].x);
            d->free.marks[i].z = number(w, d->free.marks[i].z);
            d->free.marks[i].radius = number(w, d->free.marks[i].radius);
        }
        d->free.boat_count = flags & 16u ? (unsigned)integer(w, d->free.boat_count, 1) : 0;
        if ((flags & 16u)
            && (d->free.boat_count < 1 || d->free.boat_count > BOAT_SCENE_WORK_BOATS)) {
            w->ok = false;
            break;
        }
        for (unsigned i = 0; i < d->free.boat_count; ++i)
            work_boat_wire(w, &d->free.boats[i]);
        if (flags & 32u)
            cast_wire(w, &d->free.cast);
        break;
    }
    case BOAT_PLUGIN_KIND_COURSE:
        course_payload(w, &d->course);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        match_payload(w, &d->match);
        break;
    default:
        w->ok = false;
        break;
    }
}

static void music_wire(Wire *w, BoatPluginDecoded *d)
{
    unsigned has_music = (unsigned)integer(w, d->has_music ? 1u : 0u, 1);
    if (has_music > 1) {
        w->ok = false;
        return;
    }
    d->has_music = has_music != 0;
    if (!d->has_music) {
        d->asset_size = 0;
        return;
    }
    d->asset_size = (size_t)integer(w, d->asset_size, 4);
    if (!d->asset_size || d->asset_size > BOAT_PLUGIN_ASSET_BYTES_MAX) {
        w->ok = false;
        return;
    }
    if (w->reading) {
        if (w->at + d->asset_size > w->size) {
            w->ok = false;
            return;
        }
        memcpy(d->asset, w->bytes + w->at, d->asset_size);
        w->at += d->asset_size;
    } else if (w->bytes) {
        if (w->at + d->asset_size > w->capacity) {
            w->ok = false;
            return;
        }
        memcpy(w->bytes + w->at, d->asset, d->asset_size);
        w->at += d->asset_size;
    } else {
        w->at += d->asset_size;
    }
    BoatMusicPackage *m = &d->music;
    string(w, m->cue, sizeof(m->cue));
    string(w, m->bank_id, sizeof(m->bank_id));
    string(w, m->digest, sizeof(m->digest));
    string(w, m->bank_digest, sizeof(m->bank_digest));
    m->tempo_milli_bpm = (unsigned)integer(w, m->tempo_milli_bpm, 4);
    m->beats_per_bar = (unsigned)integer(w, m->beats_per_bar, 1);
    m->ticks_per_quarter = (unsigned)integer(w, m->ticks_per_quarter, 2);
    m->phrase_ticks = (unsigned)integer(w, m->phrase_ticks, 2);
    m->transition_ticks = (unsigned)integer(w, m->transition_ticks, 2);
    m->default_mood = (unsigned)integer(w, m->default_mood, 1);
    m->voice_count = (unsigned)integer(w, m->voice_count, 1);
    m->part_count = (unsigned)integer(w, m->part_count, 1);
    m->mood_count = (unsigned)integer(w, m->mood_count, 1);
    m->note_count = (unsigned)integer(w, m->note_count, 2);
    if (m->voice_count < 1 || m->voice_count > BOAT_MUSIC_PARTS_MAX || m->part_count < 1
        || m->part_count > BOAT_MUSIC_PARTS_MAX || m->mood_count < 2
        || m->mood_count > BOAT_MUSIC_MOODS_MAX || m->note_count < 2
        || m->note_count > BOAT_MUSIC_NOTES_MAX) {
        w->ok = false;
        return;
    }
    for (unsigned i = 0; i < m->voice_count; ++i) {
        BoatMusicVoice *v = &m->voices[i];
        string(w, v->id, sizeof(v->id));
        v->wave = (BoatMusicWave)integer(w, v->wave, 1);
        if (w->reading && !boat_music_wave_is_valid(v->wave)) {
            w->ok = false;
            return;
        }
        v->attack_ms = (unsigned)integer(w, v->attack_ms, 2);
        v->release_ms = (unsigned)integer(w, v->release_ms, 2);
        v->polyphony = (unsigned)integer(w, v->polyphony, 1);
    }
    for (unsigned i = 0; i < m->part_count; ++i) {
        BoatMusicPart *p = &m->parts[i];
        string(w, p->id, sizeof(p->id));
        p->voice = (unsigned)integer(w, p->voice, 1);
    }
    for (unsigned i = 0; i < m->mood_count; ++i) {
        BoatMusicMood *mood = &m->moods[i];
        string(w, mood->id, sizeof(mood->id));
        mood->first_note = (unsigned)integer(w, mood->first_note, 2);
        mood->note_count = (unsigned)integer(w, mood->note_count, 2);
        for (unsigned k = 0; k < m->part_count; ++k) {
            mood->controls[k].gain = (uint16_t)integer(w, mood->controls[k].gain, 2);
            mood->controls[k].brightness = (uint16_t)integer(w, mood->controls[k].brightness, 2);
        }
    }
    for (unsigned i = 0; i < m->note_count; ++i) {
        BoatMusicNote *n = &m->notes[i];
        n->tick = (unsigned)integer(w, n->tick, 2);
        n->duration = (unsigned)integer(w, n->duration, 2);
        n->part = (unsigned)integer(w, n->part, 1);
        n->note = (unsigned)integer(w, n->note, 1);
        n->velocity = (unsigned)integer(w, n->velocity, 1);
    }
}

static void set_kind_has_music(BoatPluginDecoded *d, bool has_music)
{
    switch (d->kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        d->voyage.has_music = has_music;
        break;
    case BOAT_PLUGIN_KIND_RACE:
        d->race.has_music = has_music;
        break;
    case BOAT_PLUGIN_KIND_FREE:
        d->free.has_music = has_music;
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        d->course.has_music = has_music;
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        d->match.has_music = has_music;
        break;
    default:
        break;
    }
}

static bool verify_decoded_music(BoatPluginDecoded *d, BoatPluginDiagnostic *diagnostic)
{
    if (d->has_music != d->parsed.music_define)
        return false;
    set_kind_has_music(d, d->has_music);
    if (!d->has_music)
        return true;
    if (d->parsed.asset_count != 1 || d->asset_size != d->parsed.assets[0].bytes
        || strcmp(d->music.bank_id, d->parsed.assets[0].id))
        return false;
    snprintf(d->music.id, sizeof(d->music.id), "%s", d->parsed.id);
    snprintf(d->music.name, sizeof(d->music.name), "%s", d->parsed.name);
    BoatMusicPackage *bank_check = calloc(1, sizeof(*bank_check));
    if (!bank_check)
        return false;
    bool bank_ok = boat_music_bank_decode(d->asset, d->asset_size, d->parsed.assets[0].path,
        d->parsed.assets[0].bytes, d->parsed.assets[0].sha256, bank_check, diagnostic);
    if (bank_ok) {
        bank_ok = !strcmp(bank_check->bank_digest, d->music.bank_digest)
            && bank_check->voice_count == d->music.voice_count;
        for (unsigned i = 0; bank_ok && i < bank_check->voice_count; ++i)
            bank_ok = !strcmp(bank_check->voices[i].id, d->music.voices[i].id)
                && bank_check->voices[i].wave == d->music.voices[i].wave
                && bank_check->voices[i].attack_ms == d->music.voices[i].attack_ms
                && bank_check->voices[i].release_ms == d->music.voices[i].release_ms
                && bank_check->voices[i].polyphony == d->music.voices[i].polyphony;
    }
    free(bank_check);
    if (!bank_ok || boat_music_package_validate(&d->music, diagnostic) != BOAT_PLUGIN_OK)
        return false;
    char digest[65];
    if (!boat_music_package_compute_digest(&d->music, d->asset, d->asset_size, digest, diagnostic)
        || strcmp(digest, d->music.digest))
        return false;
    return true;
}

static bool encode(
    const BoatPluginDecoded *decoded, unsigned char *bytes, size_t capacity, size_t *size)
{
    Wire w = { .bytes = bytes, .capacity = capacity, .reading = false, .ok = true };
    integer(&w, BOAT_PLUGIN_WIRE_VERSION, 4);
    integer(&w, (unsigned)decoded->kind, 1);
    integer(&w, decoded->manifest_size, 4);
    if (decoded->manifest_size > BOAT_PLUGIN_MANIFEST_MAX)
        w.ok = false;
    else if (w.bytes) {
        if (w.at + decoded->manifest_size > w.capacity)
            w.ok = false;
        else {
            memcpy(w.bytes + w.at, decoded->manifest, decoded->manifest_size);
            w.at += decoded->manifest_size;
        }
    } else
        w.at += decoded->manifest_size;
    integer(&w, decoded->source_size, 4);
    if (decoded->source_size > BOAT_PLUGIN_SOURCE_MAX) {
        w.ok = false;
    } else if (w.bytes) {
        if (w.at + decoded->source_size > w.capacity)
            w.ok = false;
        else {
            memcpy(w.bytes + w.at, decoded->source, decoded->source_size);
            w.at += decoded->source_size;
        }
    } else
        w.at += decoded->source_size;
    // w.reading is false, so payload and music_wire only read fields from decoded.
    BoatPluginDecoded *mutable_decoded = (BoatPluginDecoded *)decoded;
    payload(&w, mutable_decoded);
    music_wire(&w, mutable_decoded);
    if (size)
        *size = w.at;
    return w.ok;
}

size_t boat_plugin_wire_size(const BoatPluginDecoded *decoded)
{
    size_t size = 0;
    if (!encode(decoded, NULL, 0, &size))
        return 0;
    return size;
}

bool boat_plugin_wire_encode(
    const BoatPluginDecoded *decoded, unsigned char *bytes, size_t capacity, size_t *size)
{
    return encode(decoded, bytes, capacity, size);
}

void boat_plugin_decoded_release(BoatPluginDecoded *decoded)
{
    if (decoded)
        boat_cast_release(&decoded->free.cast);
}

bool boat_plugin_wire_decode(const unsigned char *bytes, size_t size, BoatPluginDecoded *decoded,
    BoatPluginDiagnostic *diagnostic)
{
    Wire w = { .bytes = (unsigned char *)bytes, .size = size, .reading = true, .ok = true };
    *decoded = (BoatPluginDecoded) { 0 };
    if (integer(&w, 0, 4) != BOAT_PLUGIN_WIRE_VERSION)
        w.ok = false;
    decoded->kind = (BoatPluginKind)integer(&w, 0, 1);
    if (decoded->kind <= BOAT_PLUGIN_KIND_NONE || decoded->kind > BOAT_PLUGIN_KIND_MATCH)
        w.ok = false;
    decoded->manifest_size = (size_t)integer(&w, 0, 4);
    if (decoded->manifest_size > BOAT_PLUGIN_MANIFEST_MAX)
        w.ok = false;
    else if (w.at + decoded->manifest_size > w.size)
        w.ok = false;
    else {
        memcpy(decoded->manifest, w.bytes + w.at, decoded->manifest_size);
        w.at += decoded->manifest_size;
    }
    if (w.ok
        && boat_plugin_parse_manifest(
               decoded->manifest, decoded->manifest_size, NULL, &decoded->parsed, diagnostic)
            != BOAT_PLUGIN_OK)
        w.ok = false;
    if (w.ok && boat_plugin_kind_parse(decoded->parsed.kind) != decoded->kind)
        w.ok = false;
    decoded->source_size = (size_t)integer(&w, 0, 4);
    if (decoded->source_size > BOAT_PLUGIN_SOURCE_MAX)
        w.ok = false;
    else {
        if (w.at + decoded->source_size > w.size)
            w.ok = false;
        else {
            memcpy(decoded->source, w.bytes + w.at, decoded->source_size);
            w.at += decoded->source_size;
        }
    }
    if (w.ok
        && boat_plugin_check_source(
               &decoded->parsed, decoded->source, decoded->source_size, diagnostic)
            != BOAT_PLUGIN_OK)
        w.ok = false;
    if (w.ok)
        payload(&w, decoded);
    if (w.ok)
        music_wire(&w, decoded);
    if (w.ok && !verify_decoded_music(decoded, diagnostic))
        w.ok = false;
    if (!w.ok || w.at != w.size) {
        boat_plugin_decoded_release(decoded);
        if (diagnostic) {
            diagnostic->status = BOAT_PLUGIN_SCHEMA;
            snprintf(diagnostic->file, sizeof(diagnostic->file), "%s", "catalog");
            diagnostic->line = 0;
            snprintf(diagnostic->field, sizeof(diagnostic->field), "%s", "");
            snprintf(diagnostic->message, sizeof(diagnostic->message), "%s",
                w.at != w.size && w.ok ? "has trailing bytes" : "is malformed or truncated");
        }
        return false;
    }
    return true;
}

bool boat_plugin_decoded_revision(const BoatPluginDecoded *decoded, BoatPluginRevision *revision,
    BoatPluginDiagnostic *diagnostic)
{
    *revision = (BoatPluginRevision) { 0 };
    revision->manifest = decoded->parsed;
    BoatPluginStatus status;
    switch (decoded->kind) {
    case BOAT_PLUGIN_KIND_VOYAGE:
        status = boat_plugin_decode_voyage(
            &decoded->parsed, &decoded->voyage, &revision->voyage, diagnostic);
        break;
    case BOAT_PLUGIN_KIND_RACE:
        status = boat_plugin_decode_race(
            &decoded->parsed, &decoded->race, &revision->race, diagnostic);
        break;
    case BOAT_PLUGIN_KIND_FREE:
        status = boat_plugin_decode_free(
            &decoded->parsed, &decoded->free, &revision->free, diagnostic);
        break;
    case BOAT_PLUGIN_KIND_COURSE:
        status = boat_plugin_decode_course(
            &decoded->parsed, &decoded->course, &revision->course, diagnostic);
        break;
    case BOAT_PLUGIN_KIND_MATCH:
        status = boat_plugin_decode_match(
            &decoded->parsed, &decoded->match, &revision->match, diagnostic);
        break;
    default:
        status = BOAT_PLUGIN_MANIFEST;
        break;
    }
    if (status != BOAT_PLUGIN_OK)
        return false;
    if (decoded->has_music) {
        revision->music
            = boat_plugin_music_create(&decoded->music, decoded->asset, decoded->asset_size);
        if (!revision->music) {
            boat_plugin_revision_release(revision);
            if (diagnostic) {
                diagnostic->status = BOAT_PLUGIN_MEMORY;
                snprintf(diagnostic->message, sizeof(diagnostic->message),
                    "not enough memory for music package");
            }
            return false;
        }
        revision->has_music = true;
    }
    if (!boat_plugin_revision_set_source(revision, decoded->source, decoded->source_size)) {
        boat_plugin_revision_release(revision);
        if (diagnostic) {
            diagnostic->status = BOAT_PLUGIN_MEMORY;
            snprintf(diagnostic->message, sizeof(diagnostic->message),
                "not enough memory for the source");
        }
        return false;
    }
    return true;
}
