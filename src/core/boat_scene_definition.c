#include "core/boat_scene_definition.h"

#include <math.h>
#include <string.h>

static bool bounded_text(const char *value, size_t capacity)
{
    if (!value[0])
        return false;
    for (size_t i = 0; i < capacity; ++i) {
        if (!value[i])
            return true;
        unsigned char c = (unsigned char)value[i];
        if (c < 32 || c >= 127)
            return false;
    }
    return false; // unterminated
}

bool boat_scene_identifier(const char *text)
{
    if (!(*text >= 'a' && *text <= 'z'))
        return false;
    for (; *text; ++text)
        if (!((*text >= 'a' && *text <= 'z') || (*text >= '0' && *text <= '9') || *text == '_'))
            return false;
    return true;
}

static bool finite_in(float value, float low, float high)
{
    return isfinite(value) && value >= low && value <= high;
}

static void copy_text(char *out, size_t capacity, const char *value)
{
    size_t n = 0;
    while (value[n] && n + 1 < capacity) {
        out[n] = value[n];
        ++n;
    }
    out[n] = 0;
}

static bool fail(BoatSceneDiagnostic *d, const char *field, const char *message)
{
    if (d) {
        copy_text(d->field, sizeof(d->field), field);
        copy_text(d->message, sizeof(d->message), message);
    }
    return false;
}

// Build "PREFIX[INDEX]SUFFIX" without stdio or unbounded formats.
static void indexed(
    char *out, size_t capacity, const char *prefix, unsigned index, const char *suffix)
{
    size_t n = 1;
    out[0] = '\0';
    for (const char *p = prefix; *p && n + 1 < capacity; ++p) {
        out[n - 1] = *p;
        out[n++] = 0;
    }
    if (n + 1 < capacity) {
        out[n - 1] = '[';
        out[n++] = 0;
    }
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = (char)('0' + index % 10);
        index /= 10;
    } while (index && count < sizeof(digits));
    while (count && n + 1 < capacity) {
        out[n - 1] = digits[--count];
        out[n++] = 0;
    }
    if (n + 1 < capacity) {
        out[n - 1] = ']';
        out[n++] = 0;
    }
    for (const char *p = suffix; *p && n + 1 < capacity; ++p) {
        out[n - 1] = *p;
        out[n++] = 0;
    }
}

// Build "PREFIX.KEY" without stdio or unbounded formats.
static void dotted(char *out, size_t capacity, const char *prefix, const char *key)
{
    size_t n = 0;
    while (*prefix && n + 1 < capacity)
        out[n++] = *prefix++;
    if (n + 1 < capacity)
        out[n++] = '.';
    while (*key && n + 1 < capacity)
        out[n++] = *key++;
    out[n] = 0;
}

static bool unique(const BoatSceneDefinition *scene, unsigned berth, unsigned module,
    const char *id, BoatSceneDiagnostic *d, const char *field)
{
    for (unsigned i = 0; i < berth; ++i)
        if (!strcmp(scene->berths[i].id, id))
            return fail(d, field, "repeats an existing scene ID");
    for (unsigned i = 0; i < module; ++i)
        if (!strncmp(scene->modules[i].id, id, BOAT_SCENE_TEXT))
            return fail(d, field, "repeats an existing scene ID");
    return true;
}

static bool joined_edges(const BoatSceneModule *parent, const BoatSceneModule *child)
{
    float angle = child->heading - parent->heading;
    float c = fabsf(cosf(angle)), s = fabsf(sinf(angle));
    if (fminf(c, s) > .001f)
        return false;
    float dx = child->x - parent->x, dz = child->z - parent->z;
    float x = fabsf(dx * cosf(parent->heading) + dz * sinf(parent->heading));
    float z = fabsf(-dx * sinf(parent->heading) + dz * cosf(parent->heading));
    float w = parent->width * .5f + (child->width * c + child->length * s) * .5f;
    float l = parent->length * .5f + (child->length * c + child->width * s) * .5f;
    return (fabsf(x - w) <= .01f && l - z >= .25f) || (fabsf(z - l) <= .01f && w - x >= .25f);
}

// Shared by static berth hulls and M4 vessels: recipe, dimensions, colors, name and the resolved
// native geometry. BASE names the owning field, such as "scene.marina.berths[2]".
static bool check_hull(const BoatSceneBerth *b, const char *base, BoatSceneDiagnostic *d)
{
    char at[64];
    dotted(at, sizeof(at), base, "recipe");
    if (b->recipe >= BOAT_SCENE_BERTH_RECIPES)
        return fail(d, at, "is not a registered berth recipe");
    BoatModelSpec proto = boat_scene_berth_spec((BoatSceneBerthRecipe)b->recipe);
    const BoatSceneAppearance *a = &b->appearance;
    dotted(at, sizeof(at), base, "appearance.length");
    if (a->length != 0 && !finite_in(a->length, proto.length * .75f, proto.length * 1.25f))
        return fail(d, at, "must be finite, 0.75..1.25 times recipe length in metres");
    dotted(at, sizeof(at), base, "appearance.beam");
    if (a->beam != 0 && !finite_in(a->beam, proto.beam * .75f, proto.beam * 1.25f))
        return fail(d, at, "must be finite, 0.75..1.25 times recipe beam in metres");
    dotted(at, sizeof(at), base, "appearance.mast_height");
    if (a->mast_height != 0
        && (proto.mast_height == 0 || !finite_in(a->mast_height, proto.freeboard + 2, 12)))
        return fail(d, at, "requires a sailboat mast, freeboard + 2 through 12 metres");
    const BoatColor colors[] = { a->hull, a->deck, a->trim };
    const char *const suffix[] = { "appearance.hull", "appearance.deck", "appearance.trim" };
    for (unsigned c = 0; c < 3; ++c) {
        dotted(at, sizeof(at), base, suffix[c]);
        if (colors[c].a != 255 && (colors[c].a != 0 || colors[c].r || colors[c].g || colors[c].b))
            return fail(d, at, "must be opaque RGB or the all-zero inherited color");
    }
    dotted(at, sizeof(at), base, "appearance.name");
    if (!boat_model_name_valid(a->name))
        return fail(d, at,
            "must be 1..16 A-Z, 0-9, space, period, hyphen or apostrophe; include a "
            "letter/digit");
    dotted(at, sizeof(at), base, "appearance");
    if (!boat_model_spec_valid(boat_scene_berth_resolve(b)))
        return fail(d, at, "resolved recipe violates native geometry limits");
    return true;
}

static bool scene_id_taken(const BoatSceneDefinition *scene, const char *id)
{
    return boat_scene_find_berth(scene, id) || boat_scene_find_module(scene, id);
}

BoatServiceDefinition boat_scene_service_definition(const BoatSceneService *s)
{
    BoatServiceDefinition def = { (BoatServiceKind)s->kind, s->start_tick, s->dock_piece,
        s->repeat_ticks, s->runs, s->later_count, { 0 } };
    for (unsigned i = 0; i < s->later_count && i < BOAT_SERVICE_MAX_STOPS - 1; ++i)
        def.later_docks[i] = s->later[i].dock_piece;
    return def;
}

const char *boat_scene_service_stop_berth(const BoatSceneService *s, unsigned stop)
{
    if (!s || stop > s->later_count || stop > BOAT_SERVICE_MAX_STOPS - 1)
        return NULL;
    return stop ? s->later[stop - 1].berth : s->berth;
}

// M4: vessels, services and their cross-checks against berths and the traffic routes.
static bool validate_services(const BoatSceneDefinition *scene, BoatSceneDiagnostic *d)
{
    if (scene->vessel_count > BOAT_SCENE_VESSELS)
        return fail(d, "scene.marina.vessels", "exceeds the 6-vessel capacity");
    if (scene->service_count > BOAT_SCENE_SERVICES)
        return fail(d, "scene.marina.services", "exceeds the 8-service capacity");
    if (!scene->services_present)
        return scene->vessel_count || scene->service_count
            ? fail(d, "scene.marina.services", "is absent but has entries")
            : true;
    if (scene->service_count && !scene->vessel_count)
        return fail(d, "scene.marina.services", "need at least one vessel");
    char base[64], at[64];
    for (unsigned i = 0; i < scene->vessel_count; ++i) {
        const BoatSceneVessel *v = &scene->vessels[i];
        indexed(base, sizeof(base), "scene.marina.vessels", i + 1, "");
        indexed(at, sizeof(at), "scene.marina.vessels", i + 1, ".id");
        if (!bounded_text(v->id, sizeof(v->id)) || !boat_scene_identifier(v->id))
            return fail(d, at, "must be a-z, 0-9 or '_', starting with a letter");
        if (scene_id_taken(scene, v->id))
            return fail(d, at, "repeats an existing scene ID");
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(scene->vessels[j].id, v->id))
                return fail(d, at, "repeats an existing scene ID");
        BoatSceneBerth hull = { .recipe = v->recipe, .appearance = v->appearance };
        if (!check_hull(&hull, base, d))
            return false;
    }
    unsigned hulls = scene->vessel_count;
    for (unsigned i = 0; i < scene->berth_count && i < BOAT_SCENE_BERTHS; ++i)
        hulls += !scene->berths[i].empty;
    if (hulls > BOAT_SCENE_BERTHS)
        return fail(d, "scene.marina.vessels",
            "plus static berth hulls exceed the 128-hull drawing capacity");
    BoatServiceDefinition defs[BOAT_SCENE_SERVICES];
    int actor[BOAT_SCENE_SERVICES];
    for (unsigned i = 0; i < scene->service_count; ++i) {
        const BoatSceneService *s = &scene->services[i];
        indexed(at, sizeof(at), "scene.marina.services", i + 1, ".id");
        if (!bounded_text(s->id, sizeof(s->id)) || !boat_scene_identifier(s->id))
            return fail(d, at, "must be a-z, 0-9 or '_', starting with a letter");
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(scene->services[j].id, s->id))
                return fail(d, at, "repeats an existing service ID");
        indexed(at, sizeof(at), "scene.marina.services", i + 1, ".vessel");
        const BoatSceneVessel *vessel = boat_scene_find_vessel(scene, s->vessel);
        if (!vessel)
            return fail(d, at, "names a missing vessel");
        BoatModelSpec hull = boat_scene_vessel_resolve(vessel);
        const BoatSceneBerth *stop_berth[BOAT_SERVICE_MAX_STOPS];
        if (s->later_count > BOAT_SERVICE_MAX_STOPS - 1
            || (s->later_count && s->kind != BOAT_SERVICE_VISITOR)) {
            indexed(at, sizeof(at), "scene.marina.services", i + 1, ".stops");
            return fail(d, at, "are for visitors only and at most 4 calls in all");
        }
        for (unsigned k = 0; k <= s->later_count; ++k) {
            if (k)
                indexed(at, sizeof(at), "scene.marina.services", i + 1, ".stops");
            else
                indexed(at, sizeof(at), "scene.marina.services", i + 1, ".berth");
            const char *stop_id = boat_scene_service_stop_berth(s, k);
            stop_berth[k] = boat_scene_find_berth(scene, stop_id);
            if (!stop_berth[k])
                return fail(d, at, "names a missing berth");
            if (!stop_berth[k]->empty)
                return fail(d, at, "names a berth that holds a static hull; use an empty berth");
            BoatModelSpec slot = boat_scene_berth_resolve(stop_berth[k]);
            if (hull.length > slot.length + .001f || hull.beam > slot.beam + .001f)
                return fail(d, at, "names a berth too small for the vessel's length and beam");
        }
        const BoatSceneBerth *berth = stop_berth[0];
        indexed(at, sizeof(at), "scene.marina.services", i + 1, ".route");
        actor[i] = boat_scene_find_route(scene, s->route);
        if (actor[i] < 0)
            return fail(d, at, "names a missing traffic route");
        const WaterfrontRouteActor *route = &scene->traffic.actors[actor[i]];
        if (route->shape != WATERFRONT_ROUTE_OPEN_PATH || route->open_path.loop)
            return fail(d, at, "must name an open (non-looping) path route");
        for (unsigned j = 0; j < i; ++j)
            if (actor[j] == actor[i])
                return fail(d, at, "is already used by another service");
        indexed(at, sizeof(at), "scene.marina.services", i + 1, ".kind");
        if (s->kind >= BOAT_SERVICE_KINDS)
            return fail(d, at, "must be resident or visitor");
        BoatServiceDefinition def = boat_scene_service_definition(s);
        defs[i] = def;
        BoatServiceBerthPose pose = { berth->x, berth->z, berth->heading };
        BoatRoutePose got = { 0 };
        BoatServiceFault fault = boat_service_validate(&def, &route->open_path, pose, &got);
        for (unsigned k = 1; !fault && k <= s->later_count; ++k) {
            BoatServiceBerthPose later
                = { stop_berth[k]->x, stop_berth[k]->z, stop_berth[k]->heading };
            fault = boat_service_validate_stop(&def, &route->open_path, k, later, &got);
        }
        if (fault == BOAT_SERVICE_FAULT_STOPS) {
            indexed(at, sizeof(at), "scene.marina.services", i + 1, ".stops");
            return fail(
                d, at, "must follow the first dock piece in strictly increasing path order");
        }
        if (fault == BOAT_SERVICE_FAULT_DWELL) {
            indexed(at, sizeof(at), "scene.marina.services", i + 1, ".dock_piece");
            return fail(d, at, "must name a path piece with a positive dwell");
        }
        if (fault) {
            indexed(at, sizeof(at), "scene.marina.services", i + 1, ".route");
            return fail(d, at,
                fault == BOAT_SERVICE_FAULT_PATH
                    ? "is not a valid open path"
                    : "must start/end (resident) or dock (visitor) exactly at the berth pose");
        }
        for (unsigned j = 0; j < i; ++j) {
            const BoatSceneService *o = &scene->services[j];
            bool resident = s->kind == BOAT_SERVICE_RESIDENT || o->kind == BOAT_SERVICE_RESIDENT;
            bool overlap = boat_service_reservations_overlap(
                &defs[j], &scene->traffic.actors[actor[j]].open_path, &def, &route->open_path);
            bool shared = false;
            for (unsigned a = 0; a <= o->later_count && !shared; ++a)
                for (unsigned c = 0; c <= s->later_count; ++c)
                    shared |= !strcmp(
                        boat_scene_service_stop_berth(o, a), boat_scene_service_stop_berth(s, c));
            if (shared && overlap) {
                indexed(at, sizeof(at), "scene.marina.services", i + 1, ".berth");
                return fail(d, at, "double-books the berth over an arrival/stay/departure window");
            }
            if (!strcmp(o->vessel, s->vessel) && (resident || overlap)) {
                indexed(at, sizeof(at), "scene.marina.services", i + 1, ".vessel");
                return fail(
                    d, at, "has overlapping services; a resident vessel has no other service");
            }
        }
    }
    return true;
}

bool boat_scene_work_boats_validate(const BoatSceneWorkBoat *boats, unsigned count,
    const char *list, BoatSceneDiagnostic *diagnostic)
{
    char path[64];
    if (count > BOAT_SCENE_WORK_BOATS)
        return fail(diagnostic, list, "exceeds the 8-boat capacity");
    for (unsigned i = 0; i < count; ++i) {
        const BoatSceneWorkBoat *b = &boats[i];
        indexed(path, sizeof(path), list, i + 1, ".id");
        if (!bounded_text(b->id, sizeof(b->id)) || !boat_scene_identifier(b->id))
            return fail(diagnostic, path, "must be 1-23 characters of a-z, 0-9 and _");
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(boats[j].id, b->id))
                return fail(diagnostic, path, "repeats an earlier boat id");
        indexed(path, sizeof(path), list, i + 1, ".model");
        if (b->model >= BOAT_SCENE_WORK_MODELS)
            return fail(diagnostic, path, "is not a registered boat model");
        indexed(path, sizeof(path), list, i + 1, ".length");
        if (b->length != 0 && !finite_in(b->length, 3.0f, 16.0f))
            return fail(diagnostic, path, "must be between 3 and 16 m");
        indexed(path, sizeof(path), list, i + 1, ".beam");
        if (b->beam != 0 && !finite_in(b->beam, 1.2f, 5.0f))
            return fail(diagnostic, path, "must be between 1.2 and 5 m");
        indexed(path, sizeof(path), list, i + 1, ".engines");
        if (b->engines < -1 || b->engines > 2)
            return fail(diagnostic, path, "must be 0, 1 or 2");
        const BoatColor colors[] = { b->hull_color, b->deck_color, b->trim_color };
        const char *const color_names[] = { ".hull", ".deck", ".trim" };
        for (unsigned c = 0; c < 3; ++c) {
            indexed(path, sizeof(path), list, i + 1, color_names[c]);
            if (colors[c].a != 255
                && (colors[c].a != 0 || colors[c].r || colors[c].g || colors[c].b))
                return fail(diagnostic, path, "must be opaque RGB or the all-zero inherited color");
        }
        indexed(path, sizeof(path), list, i + 1, ".name");
        if (b->name[0]
            && (!bounded_text(b->name, sizeof(b->name)) || !boat_model_name_valid(b->name)))
            return fail(diagnostic, path, "must be 1-16 printable ASCII characters");
        BoatModelSpec spec = boat_scene_work_boat_spec(b);
        float length = spec.length, beam = spec.beam;
        if (b->model != BOAT_SCENE_WORK_MODEL_FLAT_DECK && !boat_model_spec_valid(spec)) {
            indexed(path, sizeof(path), list, i + 1, "");
            return fail(diagnostic, path, "visual dimensions are outside the model bounds");
        }
        if (b->has_deck) {
            indexed(path, sizeof(path), list, i + 1, ".cargo_deck.x");
            if (!finite_in(b->deck_x, 0.5f, 2.5f) || b->deck_x > beam * .52f)
                return fail(diagnostic, path, "must be 0.5-2.5 m within the hull beam");
            indexed(path, sizeof(path), list, i + 1, ".cargo_deck.y");
            if (!finite_in(b->deck_y, 0.3f, 2.0f))
                return fail(diagnostic, path, "must be between 0.3 and 2 m");
            indexed(path, sizeof(path), list, i + 1, ".cargo_deck.z");
            if (!finite_in(b->deck_z, 0.5f, 4.0f) || b->deck_z > length * .48f)
                return fail(diagnostic, path, "must be 0.5-4 m within the hull length");
        }
        if (b->has_berth) {
            indexed(path, sizeof(path), list, i + 1, ".berth");
            if (!finite_in(b->berth_left, -4.0f, 0.0f) || !finite_in(b->berth_right, 0.5f, 6.0f)
                || !(b->berth_left < b->berth_right) || !finite_in(b->berth_front, -10.0f, -0.5f)
                || !finite_in(b->berth_back, 0.5f, 12.0f) || !(b->berth_front < b->berth_back))
                return fail(diagnostic, path, "capture box bounds are out of range");
        }
        indexed(path, sizeof(path), list, i + 1, ".handling.thrust");
        if (b->thrust != 0 && !finite_in(b->thrust, 0.5f, 25.0f))
            return fail(diagnostic, path, "must be between 0.5 and 25");
        indexed(path, sizeof(path), list, i + 1, ".handling.yaw_inertia");
        if (b->yaw_inertia != 0 && !finite_in(b->yaw_inertia, 0.8f, 40.0f))
            return fail(diagnostic, path, "must be between 0.8 and 40");
        indexed(path, sizeof(path), list, i + 1, ".handling.support_fore");
        if (b->support_fore != 0
            && (!finite_in(b->support_fore, 0.6f, 8.0f) || b->support_fore > length * .48f))
            return fail(diagnostic, path, "must be 0.6-8 m and at most 0.48 * length");
        indexed(path, sizeof(path), list, i + 1, ".handling.support_across");
        if (b->support_across != 0
            && (!finite_in(b->support_across, 0.3f, 3.0f) || b->support_across > beam * .48f))
            return fail(diagnostic, path, "must be 0.3-3 m and at most 0.48 * beam");
        indexed(path, sizeof(path), list, i + 1, ".handling.pitch_inertia");
        if (b->pitch_inertia != 0 && !finite_in(b->pitch_inertia, 0.5f, 40.0f))
            return fail(diagnostic, path, "must be between 0.5 and 40");
        indexed(path, sizeof(path), list, i + 1, ".handling.roll_inertia");
        if (b->roll_inertia != 0 && !finite_in(b->roll_inertia, 0.15f, 15.0f))
            return fail(diagnostic, path, "must be between 0.15 and 15");
        indexed(path, sizeof(path), list, i + 1, ".handling.engine_arm");
        if (b->engine_arm != 0
            && (!finite_in(b->engine_arm, 0.8f, 8.0f) || b->engine_arm > length * .5f + 0.3f))
            return fail(diagnostic, path, "must be 0.8-8 m and within the stern");
        indexed(path, sizeof(path), list, i + 1, ".handling.drag_linear");
        if (b->drag_linear != 0 && !finite_in(b->drag_linear, 0.08f, 1.0f))
            return fail(diagnostic, path, "must be between 0.08 and 1.0");
        indexed(path, sizeof(path), list, i + 1, ".handling.drag_quadratic");
        if (b->drag_quadratic != 0 && !finite_in(b->drag_quadratic, 0.005f, 0.25f))
            return fail(diagnostic, path, "must be between 0.005 and 0.25");
        indexed(path, sizeof(path), list, i + 1, ".handling.planing");
        if (b->planing_mode > BOAT_SCENE_PLANING_ENABLED)
            return fail(diagnostic, path, "is invalid");
        if (b->planing_mode == BOAT_SCENE_PLANING_DISPLACEMENT) {
            if (b->planing_enter != 0 || b->planing_exit != 0)
                return fail(diagnostic, path, "cannot set thresholds on a displacement hull");
        } else if (b->planing_enter != 0 || b->planing_exit != 0) {
            if (!finite_in(b->planing_enter, 2.5f, 20.0f)
                || !finite_in(b->planing_exit, 1.5f, 19.5f)
                || !(b->planing_exit < b->planing_enter))
                return fail(diagnostic, path, "must have 1.5 <= exit < enter <= 20 m/s");
        }
        indexed(path, sizeof(path), list, i + 1, ".handling.lateral_grip");
        if (b->lateral_grip != 0 && !finite_in(b->lateral_grip, 0.3f, 3.0f))
            return fail(diagnostic, path, "must be between 0.3 and 3.0");
        indexed(path, sizeof(path), list, i + 1, ".handling.max_engine_angle");
        if (b->max_engine_angle != 0 && !finite_in(b->max_engine_angle, 0.2f, 0.85f))
            return fail(diagnostic, path, "must be between 0.2 and 0.85 rad");
        indexed(path, sizeof(path), list, i + 1, ".handling.wake_scale");
        if (b->wake_scale != 0 && !finite_in(b->wake_scale, 0.1f, 2.0f))
            return fail(diagnostic, path, "must be between 0.1 and 2.0");
        indexed(path, sizeof(path), list, i + 1, ".handling.precision_speed");
        if (b->precision_speed != 0 && !finite_in(b->precision_speed, 0.5f, 4.0f))
            return fail(diagnostic, path, "must be between 0.5 and 4.0 m/s");
        indexed(path, sizeof(path), list, i + 1, ".handling.response");
        if (b->response != 0 && !finite_in(b->response, 0.5f, 2.5f))
            return fail(diagnostic, path, "must be between 0.5 and 2.5");
    }
    return true;
}

static bool validate_work_boats(const BoatSceneDefinition *scene, BoatSceneDiagnostic *diagnostic)
{
    if (!scene->work_present && (scene->work_boat_count || scene->work_boat_start))
        return fail(diagnostic, "scene.work.boats", "is absent but has entries");
    if (scene->work_boat_count && scene->work_boat_start >= scene->work_boat_count)
        return fail(diagnostic, "scene.work.boat", "does not name an entry in scene.work.boats");
    return boat_scene_work_boats_validate(
        scene->work_boats, scene->work_boat_count, "scene.work.boats", diagnostic);
}

bool boat_scene_validate(const BoatSceneDefinition *scene, BoatSceneDiagnostic *diagnostic)
{
    char path[64];
    if (!scene)
        return fail(diagnostic, "", "is missing");
    if (scene->version != BOAT_SCENE_VERSION)
        return fail(diagnostic, "scene.version", "must be 3");
    if (scene->berth_count > BOAT_SCENE_BERTHS)
        return fail(diagnostic, "scene.marina.berths", "exceeds the 128-berth capacity");
    if (scene->module_count > BOAT_SCENE_MODULES)
        return fail(diagnostic, "scene.marina.modules", "exceeds the 64-module capacity");
    if (!scene->berths_present && scene->berth_count)
        return fail(diagnostic, "scene.marina.berths", "is absent but has entries");
    if (!scene->modules_present && scene->module_count)
        return fail(diagnostic, "scene.marina.modules", "is absent but has entries");
    if (scene->berths_present && scene->berth_count && !scene->entrance_present)
        return fail(diagnostic, "scene.marina.entrance", "is required when berths are present");
    if (scene->entrance_present
        && (!finite_in(scene->entrance_x, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT)
            || !finite_in(scene->entrance_z, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT)))
        return fail(diagnostic, "scene.marina.entrance", "must be finite within 20000 m");
    if (scene->entrance_present
        && !finite_in(
            scene->entrance_width, BOAT_SCENE_ENTRANCE_MIN_WIDTH, BOAT_SCENE_ENTRANCE_MAX_WIDTH))
        return fail(diagnostic, "scene.marina.entrance.width", "must be 4..40 m");
    for (unsigned i = 0; i < scene->berth_count; ++i) {
        const BoatSceneBerth *b = &scene->berths[i];
        indexed(path, sizeof(path), "scene.marina.berths", i + 1, "");
        char at[64];
        indexed(at, sizeof(at), "scene.marina.berths", i + 1, ".id");
        if (!bounded_text(b->id, sizeof(b->id)) || !boat_scene_identifier(b->id))
            return fail(diagnostic, at, "must be a-z, 0-9 or '_', starting with a letter");
        if (!unique(scene, i, 0, b->id, diagnostic, at))
            return false;
        char base[64];
        indexed(base, sizeof(base), "scene.marina.berths", i + 1, "");
        if (!check_hull(b, base, diagnostic))
            return false;
        indexed(at, sizeof(at), "scene.marina.berths", i + 1, ".mooring");
        if (b->mooring > BOAT_SCENE_MOORING_PONTOON)
            return fail(diagnostic, at, "must be pontoon or none");
        indexed(at, sizeof(at), "scene.marina.berths", i + 1, ".x");
        if (!finite_in(b->x, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, at, "must be finite within 20000 m");
        indexed(at, sizeof(at), "scene.marina.berths", i + 1, ".z");
        if (!finite_in(b->z, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, at, "must be finite within 20000 m");
        indexed(at, sizeof(at), "scene.marina.berths", i + 1, ".heading");
        if (!finite_in(b->heading, -6.28318531f, 6.28318531f))
            return fail(diagnostic, at, "must be finite within one turn");
    }
    if (!scene->traffic_present && scene->traffic.actor_count)
        return fail(diagnostic, "scene.traffic.vessels", "is absent but has entries");
    if (scene->traffic_present) {
        WaterfrontRouteDiagnostic route;
        if (!waterfront_route_validate(&scene->traffic, &route))
            return fail(diagnostic, route.field, route.message);
        for (unsigned i = 0; i < scene->traffic.actor_count; ++i)
            if (scene->traffic.actors[i].retain == 0xff && !(scene->traffic.actors[i].speed > 0))
                return fail(diagnostic, "scene.traffic.vessels",
                    "an authored craft needs a positive speed");
    }
    if (!scene->gulls_present && scene->gulls.flock_count)
        return fail(diagnostic, "scene.gulls.flocks", "is absent but has entries");
    if (scene->gulls_present) {
        WaterfrontFlockDiagnostic flock;
        if (!waterfront_flock_validate(&scene->gulls, &flock))
            return fail(diagnostic, flock.field, flock.message);
    }
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        indexed(path, sizeof(path), "scene.marina.modules", i + 1, "");
        char at[64];
        indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".id");
        if (!bounded_text(m->id, sizeof(m->id)) || !boat_scene_identifier(m->id))
            return fail(diagnostic, at, "must be a-z, 0-9 or '_', starting with a letter");
        if (!unique(scene, scene->berth_count, i, m->id, diagnostic, at))
            return false;
        indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".kind");
        if (m->kind >= BOAT_SCENE_MODULE_KINDS)
            return fail(diagnostic, at, "is not a registered module kind");
        indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".x");
        if (!finite_in(m->x, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, at, "must be finite within 20000 m");
        indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".z");
        if (!finite_in(m->z, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, at, "must be finite within 20000 m");
        indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".heading");
        if (!finite_in(m->heading, -6.28318531f, 6.28318531f))
            return fail(diagnostic, at, "must be finite within one turn");
        if (!finite_in(m->length, .5f, 60) || !finite_in(m->width, .5f, 20)
            || !finite_in(m->deck_height, m->kind == BOAT_SCENE_MODULE_QUAY ? 3.8f : .25f,
                m->kind == BOAT_SCENE_MODULE_QUAY ? 8 : 2))
            return fail(diagnostic, path,
                "length .5..60 m, width .5..20 m, deck_height .25..2 m (quay: 3.8..8 m)");
        if (m->kind == BOAT_SCENE_MODULE_GANGWAY) {
            indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".anchor");
            if (!finite_in(m->anchor_x, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT)
                || !finite_in(m->anchor_z, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
                return fail(diagnostic, at, "must be finite within 20000 m");
            indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".attaches");
            if (!bounded_text(m->attaches, sizeof(m->attaches))
                || !boat_scene_identifier(m->attaches))
                return fail(diagnostic, at, "must name a pontoon module");
            const BoatSceneModule *target = boat_scene_find_module(scene, m->attaches);
            if (!target || fabsf(target->deck_height - m->deck_height) > .001f
                || target->kind == BOAT_SCENE_MODULE_GANGWAY
                || target->kind == BOAT_SCENE_MODULE_QUAY)
                return fail(diagnostic, at, "must name a floating module");
        } else if (m->attaches[0]) {
            indexed(at, sizeof(at), "scene.marina.modules", i + 1, ".attaches");
            if (!bounded_text(m->attaches, sizeof(m->attaches))
                || !boat_scene_identifier(m->attaches))
                return fail(diagnostic, at, "must name an earlier floating module");
            const BoatSceneModule *parent = boat_scene_find_module(scene, m->attaches);
            if (!parent || parent >= m || parent->kind == BOAT_SCENE_MODULE_QUAY
                || parent->kind == BOAT_SCENE_MODULE_GANGWAY || m->kind == BOAT_SCENE_MODULE_QUAY
                || fabsf(parent->deck_height - m->deck_height) > .001f)
                return fail(
                    diagnostic, at, "requires an earlier floating parent at the same deck height");
            if (!joined_edges(parent, m))
                return fail(diagnostic, at,
                    "must share at least .25 m of boundary with its parent; joins are orthogonal");
        }
    }
    if (!validate_services(scene, diagnostic))
        return false;
    if (scene->work_count > BOAT_SCENE_WORK_SITES)
        return fail(diagnostic, "scene.work.sites", "exceeds the 12-site capacity");
    if (scene->work_present && !scene->work_count)
        return fail(diagnostic, "scene.work.sites", "must list at least one site");
    if (!scene->work_present && scene->work_count)
        return fail(diagnostic, "scene.work.sites", "is absent but has entries");
    if (scene->work_boat >= BOAT_SCENE_WORKBOATS)
        return fail(diagnostic, "scene.work.boat", "is not a registered workboat preset");
    if (!validate_work_boats(scene, diagnostic))
        return false;
    bool notices = false;
    for (unsigned i = 0; i < BOAT_SCENE_NOTICES; ++i)
        notices |= scene->work_notice[i][0] != 0;
    if (!scene->work_present && notices)
        return fail(diagnostic, "scene.work.notices", "is absent but has entries");
    for (unsigned i = 0; i < BOAT_SCENE_NOTICES; ++i) {
        if (!scene->work_notice[i][0])
            continue;
        char at[64];
        dotted(at, sizeof(at), "scene.work.notices", boat_scene_notice_key((BoatSceneNotice)i));
        if (!boat_scene_notice_valid(scene->work_notice[i]))
            return fail(diagnostic, at,
                "must be 1-63 printable characters with at most the {site} token and no %");
    }
    for (unsigned i = 0; i < scene->work_count; ++i) {
        const BoatSceneWorkSite *w = &scene->work[i];
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".id");
        if (!bounded_text(w->id, sizeof(w->id)) || !boat_scene_identifier(w->id))
            return fail(diagnostic, path, "must be 1-23 characters of a-z, 0-9 and _");
        for (unsigned j = 0; j < i; ++j)
            if (!strcmp(scene->work[j].id, w->id))
                return fail(diagnostic, path, "repeats an earlier site id");
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".preset");
        if (w->preset >= BOAT_SCENE_WORK_PRESETS)
            return fail(diagnostic, path, "is not a registered work-site preset");
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".cargo");
        if (w->cargo >= BOAT_SCENE_CARGO_PRESETS)
            return fail(diagnostic, path, "is not a registered cargo preset");
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".x");
        if (!finite_in(w->x, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, path, "must be finite within 20000 m");
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".z");
        if (!finite_in(w->z, -BOAT_SCENE_HALF_EXTENT, BOAT_SCENE_HALF_EXTENT))
            return fail(diagnostic, path, "must be finite within 20000 m");
        indexed(path, sizeof(path), "scene.work.sites", i + 1, ".heading");
        if (!finite_in(w->heading, -6.28318531f, 6.28318531f))
            return fail(diagnostic, path, "must be finite with magnitude at most 2 pi");
    }
    bool source = false;
    for (unsigned i = 0; i < scene->work_count; ++i)
        source |= (scene->work[i].preset == BOAT_SCENE_WORK_SERVICE_PLATFORM
                      || scene->work[i].preset == BOAT_SCENE_WORK_QUAY)
            && !scene->work[i].hidden;
    if (scene->work_count && !source)
        return fail(diagnostic, "scene.work.sites",
            "needs a visible service_platform or quay site to start from");
    return true;
}

bool boat_scene_has_content(const BoatSceneDefinition *scene)
{
    return scene
        && (scene->berths_present || scene->modules_present || scene->entrance_present
            || scene->traffic_present || scene->gulls_present || scene->berth_count
            || scene->module_count || scene->traffic.actor_count || scene->gulls.flock_count
            || scene->work_present || scene->work_count || scene->services_present
            || scene->vessel_count || scene->service_count);
}

static void fold(uint64_t *hash, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i) {
        *hash ^= p[i];
        *hash *= 1099511628211ull;
    }
}

static void value(uint64_t *hash, const char *name, float number)
{
    fold(hash, name, strlen(name) + 1);
    uint32_t bits;
    memcpy(&bits, &number, sizeof(bits));
    unsigned char bytes[4] = { (unsigned char)bits, (unsigned char)(bits >> 8),
        (unsigned char)(bits >> 16), (unsigned char)(bits >> 24) };
    fold(hash, bytes, sizeof(bytes));
}

static void count(uint64_t *hash, const char *name, unsigned number)
{
    fold(hash, name, strlen(name) + 1);
    unsigned char bytes[4] = { (unsigned char)number, (unsigned char)(number >> 8),
        (unsigned char)(number >> 16), (unsigned char)(number >> 24) };
    fold(hash, bytes, sizeof(bytes));
}

static void fold_boats(
    uint64_t *hash, const BoatSceneWorkBoat *boats, unsigned number, bool include_cosmetic)
{
    for (unsigned i = 0; i < number; ++i) {
        const BoatSceneWorkBoat *b = &boats[i];
        fold(hash, "wb.id", 6);
        fold(hash, b->id, strlen(b->id) + 1);
        count(hash, "wb.model", b->model);
        value(hash, "wb.length", b->length);
        value(hash, "wb.beam", b->beam);
        count(hash, "wb.engines", (unsigned)(b->engines + 1));
        if (include_cosmetic) {
            const unsigned char colors[] = { b->hull_color.r, b->hull_color.g, b->hull_color.b,
                b->hull_color.a, b->deck_color.r, b->deck_color.g, b->deck_color.b, b->deck_color.a,
                b->trim_color.r, b->trim_color.g, b->trim_color.b, b->trim_color.a };
            fold(hash, "wb.colors", 10);
            fold(hash, colors, sizeof(colors));
            fold(hash, "wb.name", 8);
            fold(hash, b->name, strlen(b->name) + 1);
        }
        count(hash, "wb.has_deck", (unsigned)b->has_deck);
        if (b->has_deck) {
            value(hash, "wb.dx", b->deck_x);
            value(hash, "wb.dy", b->deck_y);
            value(hash, "wb.dz", b->deck_z);
        }
        count(hash, "wb.has_berth", (unsigned)b->has_berth);
        if (b->has_berth) {
            value(hash, "wb.bl", b->berth_left);
            value(hash, "wb.br", b->berth_right);
            value(hash, "wb.bf", b->berth_front);
            value(hash, "wb.bb", b->berth_back);
        }
        value(hash, "wb.thrust", b->thrust);
        value(hash, "wb.yaw", b->yaw_inertia);
        value(hash, "wb.sf", b->support_fore);
        value(hash, "wb.sa", b->support_across);
        value(hash, "wb.pi", b->pitch_inertia);
        value(hash, "wb.ri", b->roll_inertia);
        value(hash, "wb.ea", b->engine_arm);
        value(hash, "wb.dl", b->drag_linear);
        value(hash, "wb.dq", b->drag_quadratic);
        count(hash, "wb.pm", b->planing_mode);
        value(hash, "wb.pe", b->planing_enter);
        value(hash, "wb.px", b->planing_exit);
        value(hash, "wb.lg", b->lateral_grip);
        value(hash, "wb.ma", b->max_engine_angle);
        value(hash, "wb.ws", b->wake_scale);
        value(hash, "wb.ps", b->precision_speed);
        value(hash, "wb.re", b->response);
    }
}

static void fold_work_boats(uint64_t *hash, const BoatSceneDefinition *scene, bool include_cosmetic)
{
    if (!scene->work_boat_count)
        return;
    count(hash, "work.boats", scene->work_boat_count);
    count(hash, "work.boat_start", scene->work_boat_start);
    fold_boats(hash, scene->work_boats, scene->work_boat_count, include_cosmetic);
}

uint64_t boat_scene_work_boats_digest(const BoatSceneWorkBoat *boats, unsigned number)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    count(&hash, "boats", number);
    fold_boats(&hash, boats, number, true);
    return hash;
}

uint64_t boat_scene_digest(const BoatSceneDefinition *scene)
{
    uint64_t hash = 14695981039346656037ull;
    if (!scene)
        return hash;
    count(&hash, "version", scene->version);
    unsigned char present[3] = { (unsigned char)scene->entrance_present,
        (unsigned char)scene->berths_present, (unsigned char)scene->modules_present };
    fold(&hash, "present", 8);
    fold(&hash, present, sizeof(present));
    if (scene->entrance_present) {
        value(&hash, "entrance.x", scene->entrance_x);
        value(&hash, "entrance.z", scene->entrance_z);
        value(&hash, "entrance.width", scene->entrance_width);
    }
    count(&hash, "berths", scene->berth_count);
    for (unsigned i = 0; i < scene->berth_count; ++i) {
        const BoatSceneBerth *b = &scene->berths[i];
        fold(&hash, "berth.id", 9);
        fold(&hash, b->id, strlen(b->id) + 1);
        count(&hash, "berth.recipe", b->recipe);
        count(&hash, "berth.mooring", b->mooring);
        value(&hash, "berth.x", b->x);
        value(&hash, "berth.z", b->z);
        value(&hash, "berth.heading", b->heading);
        BoatModelSpec spec = boat_scene_berth_resolve(b);
        value(&hash, "berth.length", spec.length);
        value(&hash, "berth.beam", spec.beam);
        value(&hash, "berth.mast_height", spec.mast_height);
        const unsigned char colors[] = { spec.hull.r, spec.hull.g, spec.hull.b, spec.deck.r,
            spec.deck.g, spec.deck.b, spec.trim.r, spec.trim.g, spec.trim.b };
        fold(&hash, "berth.colors", 13);
        fold(&hash, colors, sizeof(colors));
        fold(&hash, "berth.name", 11);
        fold(&hash, spec.name, strlen(spec.name) + 1);
        if (b->empty) // Static berths keep their earlier digests.
            fold(&hash, "berth.empty", 12);
    }
    count(&hash, "modules", scene->module_count);
    for (unsigned i = 0; i < scene->module_count; ++i) {
        const BoatSceneModule *m = &scene->modules[i];
        fold(&hash, "module.id", 10);
        fold(&hash, m->id, strlen(m->id) + 1);
        count(&hash, "module.kind", m->kind);
        value(&hash, "module.x", m->x);
        value(&hash, "module.z", m->z);
        value(&hash, "module.heading", m->heading);
        value(&hash, "module.length", m->length);
        value(&hash, "module.width", m->width);
        value(&hash, "module.deck_height", m->deck_height);
        value(&hash, "module.anchor.x", m->anchor_x);
        value(&hash, "module.anchor.z", m->anchor_z);
        fold(&hash, "module.attaches", 16);
        fold(&hash, m->attaches, strlen(m->attaches) + 1);
    }
    // Keep absent-traffic digests identical to L1/L2 revisions; presence itself matters
    // because a present empty list disables the compiled collection.
    if (scene->traffic_present) {
        uint64_t traffic = waterfront_route_digest(&scene->traffic);
        fold(&hash, "traffic", 8);
        count(&hash, "traffic.actors", scene->traffic.actor_count);
        fold(&hash, &traffic, sizeof(traffic));
    }
    // Absent services keep every earlier digest unchanged.
    if (scene->services_present) {
        fold(&hash, "services", 9);
        count(&hash, "vessels", scene->vessel_count);
        for (unsigned i = 0; i < scene->vessel_count; ++i) {
            const BoatSceneVessel *v = &scene->vessels[i];
            BoatModelSpec spec = boat_scene_vessel_resolve(v);
            fold(&hash, "vessel.id", 10);
            fold(&hash, v->id, strlen(v->id) + 1);
            count(&hash, "vessel.recipe", v->recipe);
            value(&hash, "vessel.length", spec.length);
            value(&hash, "vessel.beam", spec.beam);
            value(&hash, "vessel.mast_height", spec.mast_height);
            const unsigned char colors[] = { spec.hull.r, spec.hull.g, spec.hull.b, spec.deck.r,
                spec.deck.g, spec.deck.b, spec.trim.r, spec.trim.g, spec.trim.b };
            fold(&hash, "vessel.colors", 14);
            fold(&hash, colors, sizeof(colors));
            fold(&hash, "vessel.name", 12);
            fold(&hash, spec.name, strlen(spec.name) + 1);
        }
        count(&hash, "services", scene->service_count);
        for (unsigned i = 0; i < scene->service_count; ++i) {
            const BoatSceneService *sv = &scene->services[i];
            fold(&hash, "service.id", 11);
            fold(&hash, sv->id, strlen(sv->id) + 1);
            fold(&hash, sv->vessel, strlen(sv->vessel) + 1);
            fold(&hash, sv->berth, strlen(sv->berth) + 1);
            fold(&hash, sv->route, strlen(sv->route) + 1);
            count(&hash, "service.kind", sv->kind);
            count(&hash, "service.dock", sv->dock_piece);
            count(&hash, "service.start", sv->start_tick);
            if (sv->runs > 1) { // One-shot services keep their earlier digests.
                count(&hash, "service.repeat", sv->repeat_ticks);
                count(&hash, "service.runs", sv->runs);
            }
            for (unsigned k = 0; k < sv->later_count && k < BOAT_SERVICE_MAX_STOPS - 1; ++k) {
                fold(&hash, "service.later", 14);
                fold(&hash, sv->later[k].berth, strlen(sv->later[k].berth) + 1);
                count(&hash, "service.later_dock", sv->later[k].dock_piece);
            }
        }
    }
    if (scene->gulls_present) {
        uint64_t gulls = waterfront_flock_digest(&scene->gulls);
        fold(&hash, "gulls", 6);
        count(&hash, "gulls.flocks", scene->gulls.flock_count);
        fold(&hash, &gulls, sizeof(gulls));
    }
    // Absent work keeps every earlier digest unchanged.
    if (scene->work_present) {
        fold(&hash, "work", 5);
        count(&hash, "work.sites", scene->work_count);
        for (unsigned i = 0; i < scene->work_count; ++i) {
            const BoatSceneWorkSite *w = &scene->work[i];
            fold(&hash, "work.id", 8);
            fold(&hash, w->id, strlen(w->id) + 1);
            count(&hash, "work.preset", w->preset);
            count(&hash, "work.cargo", w->cargo);
            value(&hash, "work.x", w->x);
            value(&hash, "work.z", w->z);
            value(&hash, "work.heading", w->heading);
            if (w->hidden) // Visible sites keep their S1b digests.
                fold(&hash, "work.hidden", 12);
        }
        // The default workboat keeps every S1a/S1b/S1c digest unchanged.
        if (scene->work_boat) {
            fold(&hash, "work.boat", 10);
            count(&hash, "work.boat", scene->work_boat);
        }
        fold_work_boats(&hash, scene, true);
        for (unsigned i = 0; i < BOAT_SCENE_NOTICES; ++i) {
            if (!scene->work_notice[i][0])
                continue;
            fold(&hash, "work.notice", 12);
            count(&hash, "work.notice", i);
            fold(&hash, scene->work_notice[i], strlen(scene->work_notice[i]) + 1);
        }
    }
    return hash;
}

uint64_t boat_scene_work_digest(const BoatSceneDefinition *scene)
{
    uint64_t hash = 14695981039346656037ull;
    if (!scene)
        return hash;
    count(&hash, "work.present", (unsigned)scene->work_present);
    count(&hash, "work.sites", scene->work_count);
    for (unsigned i = 0; i < scene->work_count; ++i) {
        const BoatSceneWorkSite *w = &scene->work[i];
        fold(&hash, "work.id", 8);
        fold(&hash, w->id, strlen(w->id) + 1);
        count(&hash, "work.preset", w->preset);
        count(&hash, "work.cargo", w->cargo);
        value(&hash, "work.x", w->x);
        value(&hash, "work.z", w->z);
        value(&hash, "work.heading", w->heading);
        count(&hash, "work.hidden", (unsigned)w->hidden);
    }
    count(&hash, "work.boat", scene->work_boat);
    fold_work_boats(&hash, scene, false);
    return hash;
}

bool boat_scene_same_except_cosmetics(
    const BoatSceneDefinition *a, const BoatSceneDefinition *b, bool berth_appearance)
{
    if (!a || !b || a->gulls_present != b->gulls_present || a->work_present != b->work_present)
        return false;
    BoatSceneDefinition ca = *a, cb = *b;
    for (unsigned i = 0; berth_appearance && i < BOAT_SCENE_BERTHS; ++i) {
        ca.berths[i].appearance.hull = cb.berths[i].appearance.hull = (BoatColor) { 0 };
        ca.berths[i].appearance.deck = cb.berths[i].appearance.deck = (BoatColor) { 0 };
        ca.berths[i].appearance.trim = cb.berths[i].appearance.trim = (BoatColor) { 0 };
        memset(ca.berths[i].appearance.name, 0, BOAT_MODEL_NAME_BYTES);
        memset(cb.berths[i].appearance.name, 0, BOAT_MODEL_NAME_BYTES);
    }
    for (unsigned i = 0; berth_appearance && i < BOAT_SCENE_WORK_BOATS; ++i) {
        ca.work_boats[i].hull_color = cb.work_boats[i].hull_color = (BoatColor) { 0 };
        ca.work_boats[i].deck_color = cb.work_boats[i].deck_color = (BoatColor) { 0 };
        ca.work_boats[i].trim_color = cb.work_boats[i].trim_color = (BoatColor) { 0 };
        memset(ca.work_boats[i].name, 0, BOAT_MODEL_NAME_BYTES);
        memset(cb.work_boats[i].name, 0, BOAT_MODEL_NAME_BYTES);
    }
    for (unsigned i = 0; i < WATERFRONT_FLOCKS; ++i) {
        ca.gulls.flocks[i].cue_count = 0;
        cb.gulls.flocks[i].cue_count = 0;
    }
    return boat_scene_digest(&ca) == boat_scene_digest(&cb);
}

const char *boat_scene_berth_recipe_name(BoatSceneBerthRecipe recipe)
{
    static const char *const names[BOAT_SCENE_BERTH_RECIPES]
        = { "skiff", "runabout", "sailboat", "cruiser", "speedboat", "sailboat_7m", "workboat" };
    return recipe < BOAT_SCENE_BERTH_RECIPES ? names[recipe] : "unknown";
}

bool boat_scene_berth_recipe_from_name(const char *name, BoatSceneBerthRecipe *recipe)
{
    for (unsigned i = 0; i < BOAT_SCENE_BERTH_RECIPES; ++i)
        if (!strcmp(name, boat_scene_berth_recipe_name((BoatSceneBerthRecipe)i))) {
            *recipe = (BoatSceneBerthRecipe)i;
            return true;
        }
    return false;
}

const char *boat_scene_module_kind_name(BoatSceneModuleKind kind)
{
    static const char *const names[BOAT_SCENE_MODULE_KINDS]
        = { "walkway", "platform", "gangway", "quay_deck", "finger_pier" };
    return kind < BOAT_SCENE_MODULE_KINDS ? names[kind] : "unknown";
}

bool boat_scene_module_kind_from_name(const char *name, BoatSceneModuleKind *kind)
{
    for (unsigned i = 0; i < BOAT_SCENE_MODULE_KINDS; ++i)
        if (!strcmp(name, boat_scene_module_kind_name((BoatSceneModuleKind)i))) {
            *kind = (BoatSceneModuleKind)i;
            return true;
        }
    return false;
}

const char *boat_scene_mooring_name(BoatSceneMooring mooring)
{
    static const char *const names[] = { "none", "pontoon", "quay" };
    return mooring <= BOAT_SCENE_MOORING_QUAY ? names[mooring] : "unknown";
}

bool boat_scene_mooring_from_name(const char *name, BoatSceneMooring *mooring)
{
    for (unsigned i = 0; i <= BOAT_SCENE_MOORING_PONTOON; ++i)
        if (!strcmp(name, boat_scene_mooring_name((BoatSceneMooring)i))) {
            *mooring = (BoatSceneMooring)i;
            return true;
        }
    return false;
}

BoatModelKind boat_scene_berth_kind(BoatSceneBerthRecipe recipe)
{
    static const BoatModelKind kinds[BOAT_SCENE_BERTH_RECIPES]
        = { BOAT_MODEL_SKIFF, BOAT_MODEL_RUNABOUT, BOAT_MODEL_SAILBOAT, BOAT_MODEL_CRUISER,
              BOAT_MODEL_SPEEDBOAT, BOAT_MODEL_SAILBOAT, BOAT_MODEL_WORKBOAT };
    return recipe < BOAT_SCENE_BERTH_RECIPES ? kinds[recipe] : BOAT_MODEL_SKIFF;
}

BoatModelSpec boat_scene_berth_spec(BoatSceneBerthRecipe recipe)
{
    if (recipe >= BOAT_SCENE_BERTH_RECIPES)
        return (BoatModelSpec) { 0 };
    BoatModelSpec spec = boat_model_preset(boat_scene_berth_kind(recipe));
    spec.fenders = true;
    if (recipe == BOAT_SCENE_BERTH_SAILBOAT_7M) {
        spec.length = 7;
        spec.beam = 2.35f;
        spec.mast_height = 7.5f;
        spec.cabin_length = 2.5f;
        spec.hull = (BoatColor) { 229, 223, 203, 255 };
        spec.trim = (BoatColor) { 75, 117, 108, 255 };
    }
    return spec;
}

BoatModelSpec boat_scene_berth_resolve(const BoatSceneBerth *b)
{
    BoatModelSpec s = boat_scene_berth_spec((BoatSceneBerthRecipe)b->recipe);
    const BoatSceneAppearance *a = &b->appearance;
    if (a->length != 0) {
        float ratio = a->length / s.length;
        s.cabin_length *= ratio;
        s.cabin_offset *= ratio;
        s.length = a->length;
    }
    if (a->beam != 0)
        s.beam = a->beam;
    if (a->mast_height != 0)
        s.mast_height = a->mast_height;
    if (a->hull.a)
        s.hull = a->hull;
    if (a->deck.a)
        s.deck = a->deck;
    if (a->trim.a)
        s.trim = a->trim;
    memcpy(s.name, a->name, sizeof(s.name));
    return s;
}

void boat_scene_berth_canonicalize(BoatSceneBerth *b)
{
    BoatModelSpec base = boat_scene_berth_spec((BoatSceneBerthRecipe)b->recipe);
    BoatSceneAppearance *a = &b->appearance;
    if (a->length == base.length)
        a->length = 0;
    if (a->beam == base.beam)
        a->beam = 0;
    if (a->mast_height == base.mast_height)
        a->mast_height = 0;
    if (!memcmp(&a->hull, &base.hull, sizeof(BoatColor)))
        a->hull = (BoatColor) { 0 };
    if (!memcmp(&a->deck, &base.deck, sizeof(BoatColor)))
        a->deck = (BoatColor) { 0 };
    if (!memcmp(&a->trim, &base.trim, sizeof(BoatColor)))
        a->trim = (BoatColor) { 0 };
}

float boat_scene_module_distance(const BoatSceneModule *m, float x, float z)
{
    float dx = x - m->x, dz = z - m->z;
    float c = cosf(m->heading), s = sinf(m->heading);
    return hypotf(fmaxf(0, fabsf(dx * c + dz * s) - m->width * .5f),
        fmaxf(0, fabsf(-dx * s + dz * c) - m->length * .5f));
}

const BoatSceneBerth *boat_scene_find_berth(const BoatSceneDefinition *scene, const char *id)
{
    if (!scene || !id)
        return NULL;
    for (unsigned i = 0; i < scene->berth_count; ++i)
        if (!strcmp(scene->berths[i].id, id))
            return &scene->berths[i];
    return NULL;
}

const BoatSceneVessel *boat_scene_find_vessel(const BoatSceneDefinition *scene, const char *id)
{
    if (!scene || !id)
        return NULL;
    for (unsigned i = 0; i < scene->vessel_count && i < BOAT_SCENE_VESSELS; ++i)
        if (!strncmp(scene->vessels[i].id, id, BOAT_SCENE_TEXT))
            return &scene->vessels[i];
    return NULL;
}

BoatModelSpec boat_scene_vessel_resolve(const BoatSceneVessel *vessel)
{
    BoatSceneBerth hull = { .recipe = vessel->recipe, .appearance = vessel->appearance };
    return boat_scene_berth_resolve(&hull);
}

int boat_scene_find_route(const BoatSceneDefinition *scene, const char *id)
{
    if (!scene || !id)
        return -1;
    for (unsigned i = 0; i < scene->traffic.actor_count && i < WATERFRONT_ROUTE_ACTORS; ++i)
        if (!strncmp(scene->traffic.actors[i].id, id, WATERFRONT_ROUTE_TEXT))
            return (int)i;
    return -1;
}

const BoatSceneModule *boat_scene_find_module(const BoatSceneDefinition *scene, const char *id)
{
    if (!scene || !id)
        return NULL;
    for (unsigned i = 0; i < scene->module_count; ++i)
        if (!strncmp(scene->modules[i].id, id, BOAT_SCENE_TEXT))
            return &scene->modules[i];
    return NULL;
}

static const char *const work_presets[] = { "service_platform", "receiving_platform", "quay" };

const char *boat_scene_work_preset_name(BoatSceneWorkPreset preset)
{
    return (unsigned)preset < BOAT_SCENE_WORK_PRESETS ? work_presets[preset] : "unknown";
}

bool boat_scene_work_preset_from_name(const char *name, BoatSceneWorkPreset *preset)
{
    for (unsigned i = 0; i < BOAT_SCENE_WORK_PRESETS; ++i)
        if (!strcmp(name, work_presets[i])) {
            *preset = (BoatSceneWorkPreset)i;
            return true;
        }
    return false;
}

static const char *const workboats[] = { "flat_deck" };

const char *boat_scene_workboat_name(BoatSceneWorkboat b)
{
    return (unsigned)b < BOAT_SCENE_WORKBOATS ? workboats[b] : "unknown";
}

bool boat_scene_workboat_from_name(const char *name, BoatSceneWorkboat *b)
{
    for (unsigned i = 0; i < BOAT_SCENE_WORKBOATS; ++i)
        if (!strcmp(name, workboats[i])) {
            *b = (BoatSceneWorkboat)i;
            return true;
        }
    return false;
}

static const char *const work_models[BOAT_SCENE_WORK_MODELS]
    = { "flat_deck", "skiff", "runabout", "cruiser", "sailboat", "workboat", "speedboat" };

const char *boat_scene_work_model_name(BoatSceneWorkModel model)
{
    return (unsigned)model < BOAT_SCENE_WORK_MODELS ? work_models[model] : "unknown";
}

bool boat_scene_work_model_from_name(const char *name, BoatSceneWorkModel *model)
{
    if (!name)
        return false;
    for (unsigned i = 0; i < BOAT_SCENE_WORK_MODELS; ++i)
        if (!strcmp(name, work_models[i])) {
            *model = (BoatSceneWorkModel)i;
            return true;
        }
    return false;
}

int boat_scene_find_work_boat(const BoatSceneDefinition *scene, const char *id)
{
    if (!scene || !id)
        return -1;
    for (unsigned i = 0; i < scene->work_boat_count; ++i)
        if (!strncmp(scene->work_boats[i].id, id, BOAT_SCENE_TEXT))
            return (int)i;
    return -1;
}

BoatModelSpec boat_scene_work_boat_spec(const BoatSceneWorkBoat *boat)
{
    static const BoatModelKind kinds[BOAT_SCENE_WORK_MODELS] = {
        BOAT_MODEL_WORKBOAT, // flat_deck uses its own box mesh; dimensions overridden below.
        BOAT_MODEL_SKIFF,
        BOAT_MODEL_RUNABOUT,
        BOAT_MODEL_CRUISER,
        BOAT_MODEL_SAILBOAT,
        BOAT_MODEL_WORKBOAT,
        BOAT_MODEL_SPEEDBOAT,
    };
    BoatSceneWorkModel model = boat && boat->model < BOAT_SCENE_WORK_MODELS
        ? (BoatSceneWorkModel)boat->model
        : BOAT_SCENE_WORK_MODEL_FLAT_DECK;
    BoatModelSpec spec = boat_model_preset(kinds[model]);
    if (model == BOAT_SCENE_WORK_MODEL_FLAT_DECK) {
        spec.length = 4.6f;
        spec.beam = 2.6f;
        spec.draft = .4f;
        spec.freeboard = .75f;
        spec.cabin_length = 0;
        spec.cabin_height = 0;
        spec.engines = 1;
        spec.work_deck = true;
    }
    if (!boat)
        return spec;
    if (boat->length > 0)
        spec.length = boat->length;
    if (boat->beam > 0)
        spec.beam = boat->beam;
    if (boat->engines >= 0)
        spec.engines = boat->engines;
    if (boat->hull_color.a)
        spec.hull = boat->hull_color;
    if (boat->deck_color.a)
        spec.deck = boat->deck_color;
    if (boat->trim_color.a)
        spec.trim = boat->trim_color;
    if (boat->name[0]) {
        memcpy(spec.name, boat->name, sizeof(spec.name));
        spec.name[sizeof(spec.name) - 1] = 0;
    }
    return spec;
}

static const char *const cargo_presets[] = { "crate", "parcel" };

const char *boat_scene_cargo_preset_name(BoatSceneCargoPreset preset)
{
    return (unsigned)preset < BOAT_SCENE_CARGO_PRESETS ? cargo_presets[preset] : "unknown";
}

bool boat_scene_cargo_preset_from_name(const char *name, BoatSceneCargoPreset *preset)
{
    for (unsigned i = 0; i < BOAT_SCENE_CARGO_PRESETS; ++i)
        if (!strcmp(name, cargo_presets[i])) {
            *preset = (BoatSceneCargoPreset)i;
            return true;
        }
    return false;
}

static const char *const notice_keys[BOAT_SCENE_NOTICES]
    = { "delivered", "built", "supplied", "returned" };

const char *boat_scene_notice_key(BoatSceneNotice n)
{
    return (unsigned)n < BOAT_SCENE_NOTICES ? notice_keys[n] : "unknown";
}

bool boat_scene_notice_valid(const char *text)
{
    if (!text)
        return false;
    size_t length = strlen(text);
    if (length < 1 || length > 63)
        return false;
    for (const char *p = text; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c > 126 || c == '%')
            return false;
        if (c == '{' || c == '}') {
            if (strncmp(p, "{site}", 6))
                return false;
            p += 5;
        }
    }
    return true;
}
