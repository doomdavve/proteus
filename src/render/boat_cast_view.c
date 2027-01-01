#include "render/boat_cast_view.h"

#include "core/boat_convoy.h"
#include "core/boat_math.h"
#include "core/boat_pose.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_figure.h"

#include <math.h>
#include <string.h>

static float ease(float t, float begin, float end)
{
    const float u = boat_clamp((t - begin) / (end - begin), 0, 1);
    return u * u * (3 - 2 * u);
}

// Renderer X is reflected, and faces and fronts are local +Z.
static BoatVec3 at(const BoatCastSpot *spot) { return (BoatVec3) { -spot->x, spot->y, spot->z }; }
static float turned(const BoatCastSpot *spot) { return spot->heading + BOAT_PI; }

static bool far_off(BoatVec3 p, BoatVec3 player, float range)
{
    return !(hypotf(p.x - player.x, p.z - player.z) < range);
}

static bool crossed(const BoatCastView *view, unsigned person)
{
    return view->cross[person / 64] >> person % 64 & 1;
}

static void person(const BoatCast *cast, const BoatCastPerson *p, bool cross, double time,
    BoatVec3 player, BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    BoatVec3 position = at(&p->spot);
    const float dx = player.x - position.x, dz = player.z - position.z, away = hypotf(dx, dz);
    const float clock = isfinite(time) ? (float)remainder(time, 40 * BOAT_PI) : 0;
    const float speed = hypotf(velocity.x, velocity.z);
    // Metres a second that the boat comes closer by.
    const float coming = away > 1 ? -(velocity.x * dx + velocity.z * dz) / away : 0;
    float heading = turned(&p->spot), look = 1 - ease(away, 70, 110);
    BoatFigurePose pose = { 0 };
    switch (p->manner) {
    case BOAT_CAST_STIRS:
        look = 1 - ease(away, 200, 260);
        pose.reach = .95f + .3f * sinf(clock * 2.2f);
        pose.wave = look * ease(coming, .5f, 3) * (2.5f + .35f * sinf(clock * 7));
        break;
    case BOAT_CAST_POLISHES:
        look = 1 - ease(away, 45, 70);
        pose.reach = boat_lerp(1.7f + .35f * sinf(clock * 6), 0, look);
        pose.wave = look * ease(speed, .8f, 3) * (2.6f + .4f * sinf(clock * 8));
        position.x += (1 - look) * .12f * sinf(clock * 1.5f) * cosf(heading);
        position.z -= (1 - look) * .12f * sinf(clock * 1.5f) * sinf(heading);
        break;
    case BOAT_CAST_FISHES: {
        const float bite = ease(sinf(clock * .45f), .9f, 1); // Once in a while there is something.
        look = 0;
        pose.reach = .8f + .03f * sinf(clock * 1.3f) + bite * (.35f + .1f * sinf(clock * 11));
        break;
    }
    case BOAT_CAST_CONDUCTS: {
        const float wide = look * ease(coming, .5f, 3);
        look *= .6f; // The choir is still over there.
        pose.reach = .9f + (.25f + .2f * wide) * sinf(clock * 2.4f);
        pose.wave = 1.7f + .3f * wide + (.45f + .3f * wide) * sinf(clock * 2.4f + .4f);
        break;
    }
    case BOAT_CAST_CHATS:
        look = 1 - ease(away, 45, 70);
        pose.nod = (1 - look) * .05f * (1 + sinf(clock * 2.1f));
        pose.reach = (1 - look) * (.7f + .35f * sinf(clock * 1.7f) * sinf(clock * .6f));
        pose.wave = look * ease(speed, .8f, 3) * (2.6f + .4f * sinf(clock * 8));
        break;
    case BOAT_CAST_STANDS:
        look = 1 - ease(away, 60, 100);
        pose.nod = .03f * ease(sinf(clock * .4f), .9f, 1);
        break;
    case BOAT_CAST_SITS:
        look = .6f * (1 - ease(away, 60, 100));
        position.y -= .3f * p->size * p->tall; // The feet are on the ground.
        pose.seated = true;
        pose.reach = .55f + .03f * sinf(clock * 1.1f);
        pose.wave = 1.6f * look * ease(coming, .5f, 3) * (2.5f + .4f * sinf(clock * 7));
        break;
    case BOAT_CAST_SLEEPS:
        look = 0;
        position.y -= .3f * p->size * p->tall;
        pose.seated = true;
        pose.reach = .5f;
        pose.nod = .11f + .03f * sinf(clock * .9f); // Breathing.
        break;
    case BOAT_CAST_ROWS: {
        const float stroke = sinf(clock * 2.4f);
        look = 0;
        position.y -= .3f * p->size * p->tall;
        pose.seated = true;
        pose.reach = .95f + .45f * stroke;
        pose.nod = .04f * (1 + stroke);
        break;
    }
    case BOAT_CAST_DANCES: { // Two hops to one side and two to the other, and now and then round.
        const float beat = clock * 5.2f, hop = fabsf(sinf(beat));
        const float turn = ease(sinf(clock * .65f), .6f, 1);
        look = 0;
        position.x += .3f * sinf(beat / 2) * cosf(heading);
        position.z -= .3f * sinf(beat / 2) * sinf(heading);
        position.y += .2f * hop;
        heading += .35f * sinf(beat / 2) + 2 * BOAT_PI * turn;
        pose.stride = .4f * sinf(beat);
        pose.reach = .7f + .5f * hop;
        pose.wave = 2.5f + .4f * sinf(beat);
        break;
    }
    case BOAT_CAST_PRACTISES:
        if (away > 60) { // Nobody is looking.
            const float jump = fabsf(sinf(clock * 4));
            look = 0;
            position.x += .8f * sinf(heading);
            position.z += .8f * cosf(heading);
            position.y += .5f * jump;
            pose.reach = 1 + 2.6f * jump;
            pose.stride = .45f * jump;
        } else {
            look *= .35f; // As far as an old neck turns.
            position.y -= .3f * p->size;
            pose.seated = true;
            pose.reach = .75f;
            pose.nod = .07f * ease(sinf(clock * .5f), .8f, 1);
        }
        break;
    default:
        pose.wave = look * ease(speed, .8f, 3) * (2.65f + .4f * sinf(clock * 9));
        break;
    }
    if (cross && p->manner != BOAT_CAST_SLEEPS) { // A fist, at whoever made that wave.
        look = 1;
        pose.reach = .3f;
        pose.wave = 2.3f + .45f * sinf(clock * 15);
        pose.nod = .03f * fabsf(sinf(clock * 7.5f));
    }
    heading += look * remainderf(atan2f(dx, dz) - heading, 2 * BOAT_PI);
    const BoatFigure figure = boat_figure_of(cast, p);
    boat_figure_draw(frame, &figure, position, heading, pose);
}

_Static_assert(BOAT_CONVOY_AWAKE <= WATERFRONT_HARBOR_CAST, "every boat has a hull slot");
_Static_assert(BOAT_CAST_CLEARINGS <= WATERFRONT_CLEARINGS, "every clearing has room");

int boat_cast_clearings(const BoatCastView *view, WaterfrontClearing out[WATERFRONT_CLEARINGS])
{
    int count = 0;
    for (unsigned i = 0; view->cast && i < view->cast->thing_count; ++i) {
        const BoatCastThing *t = &view->cast->things[i];
        const BoatVec3 base = t->clears.base, size = t->clears.size;
        if (!boat_cast_has(view, i) || !(size.x > 0))
            continue;
        out[count++] = (WaterfrontClearing) { .origin = at(&t->spot),
            .heading = turned(&t->spot),
            .low = { base.x - size.x / 2, base.y, base.z - size.z / 2 },
            .high = { base.x + size.x / 2, base.y + size.y, base.z + size.z / 2 } };
    }
    return count;
}

// Boxes as somebody at ORIGIN has them who faces HEADING.
static void boxes(const BoatCast *cast, BoatCastBoxes list, BoatVec3 origin, float heading,
    WaterfrontSceneFrame *frame)
{
    for (unsigned k = 0; k < list.count; ++k) {
        const BoatCastBox *b = &cast->boxes[list.first + k];
        const int at = frame->scenery_count;
        BoatVec3 middle = b->base;
        middle.y += b->size.y / 2;
        boat_figure_part(frame, origin, heading, middle, b->size, b->color, b->lean);
        if (frame->scenery_count > at)
            frame->scenery[at].glows = b->glows;
    }
}

// What was added since FIRST is in a hull's own coordinates. Put it into HULL.
static void mount(WaterfrontSceneFrame *frame, int first, Transform3D hull)
{
    const BoatMat4 turn = boat_mat4_rotate_xyz(hull.rotation);
    for (int i = first; i < frame->scenery_count; ++i) {
        Transform3D *t = &frame->scenery[i].transform;
        t->position = boat_vec3_add(hull.position, boat_vec3_transform(t->position, turn));
        t->rotation = boat_pose_euler(boat_mat4_mul(boat_mat4_rotate_xyz(t->rotation), turn));
    }
}

// Everything aboard the boat ID, which has HULL. PLAYER and VELOCITY are as seen from it.
static void aboard(const BoatCastView *view, const char *id, Transform3D hull, double time,
    BoatVec3 player, BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    const BoatCast *cast = view->cast;
    const int first = frame->scenery_count;
    // In the hull's coordinates its bow is -Z, and ahead is positive in a spot.
    for (unsigned i = 0; i < cast->person_count; ++i)
        if (boat_cast_here(view, i) && !strcmp(cast->people[i].aboard, id)) {
            BoatCastPerson p = cast->people[i];
            p.spot.z = -p.spot.z;
            person(cast, &p, crossed(view, i), time + i * 1.7, player, velocity, frame);
        }
    for (unsigned i = 0; i < cast->thing_count; ++i)
        if (boat_cast_has(view, i) && !strcmp(cast->things[i].aboard, id)) {
            BoatCastSpot spot = cast->things[i].spot;
            spot.z = -spot.z;
            boxes(cast, cast->things[i].boxes, at(&spot), turned(&spot), frame);
        }
    mount(frame, first, hull);
}

// Two lines from the stern, that spread and fade.
static void trail(const BoatCastAfloat *afloat, const BoatModelSpec *look, BoatWater water,
    double time, WaterfrontTrafficFrame *traffic)
{
    const BoatVec2 now = { sinf(afloat->heading), -cosf(afloat->heading) };
    for (int side = -1; side <= 1; side += 2) {
        BoatVec3 from = { 0 };
        float speed = 0, age = 0;
        for (int j = -1; j < BOAT_CAST_WAKE; ++j) {
            const BoatVec2 way = j < 0 ? now : afloat->wake[j].forward;
            const BoatVec2 middle = j < 0 ? afloat->position : afloat->wake[j].position;
            const float then = j < 0 ? afloat->speed : afloat->wake[j].speed;
            const float old = j < 0 ? 0 : afloat->wake_age + (float)j * BOAT_CAST_WAKE_STEP;
            const float out = (float)side * (look->beam * .4f + .3f * old);
            const BoatVec2 p = { middle.x - way.x * look->length * .5f - way.y * out,
                middle.y - way.y * look->length * .5f + way.x * out };
            const BoatVec3 to = { -p.x, 0, p.y };
            const float strength = boat_clamp((fminf(speed, then) - .6f) / 4, 0, 1);
            const float left = 1 - (age + old) / 2 / (BOAT_CAST_WAKE * BOAT_CAST_WAKE_STEP);
            if (j >= 0 && strength > 0 && left > 0 && boat_vec3_dist(from, to) < 14)
                waterfront_traffic_trail(
                    water, time, traffic, from, to, .5f * strength, left * strength);
            from = to;
            speed = then;
            age = old;
        }
    }
}

// PLAYER and VELOCITY as somebody aboard sees them, in the hull's coordinates but for its tilt.
static BoatVec3 seen(BoatVec3 v, float heading)
{
    return boat_vec3_transform(v, boat_mat4_rotate_y(-heading));
}

static void boats(const BoatCastView *view, BoatWater water, double time, BoatVec3 player,
    BoatVec3 velocity, WaterfrontSceneFrame *frame)
{
    WaterfrontHarborFrame *harbor = &frame->harbor;
    const BoatCast *cast = view->cast;
    // The renderers keep a model for each slot, so a boat keeps its own for as long as it is awake.
    const int first_slot = harbor->berth_count;
    for (unsigned i = 0; view->afloat && i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        const BoatCastAfloat *a = &view->afloat[i];
        if (!a->hull || !boat_cast_floats(view, i)
            || first_slot + a->hull > WATERFRONT_HARBOR_HULLS)
            continue;
        const int slot = first_slot + a->hull - 1;
        for (; harbor->berth_count <= slot; ++harbor->berth_count) { // Nobody's, so far.
            harbor->recipes[harbor->berth_count] = BOAT_SCENE_BERTH_WORKBOAT;
            harbor->specs[harbor->berth_count] = boat_scene_berth_spec(BOAT_SCENE_BERTH_WORKBOAT);
            harbor->visible[harbor->berth_count] = false;
            harbor->boats[harbor->berth_count] = (Transform3D) { .scale = { 1, 1, 1 } };
        }
        const BoatVec3 middle = { -a->position.x, 0, a->position.y };
        harbor->recipes[slot] = BOAT_SCENE_BERTH_WORKBOAT;
        harbor->specs[slot] = b->look;
        harbor->visible[slot] = a->shown && !far_off(middle, player, 1500);
        if (!harbor->visible[slot])
            continue;
        Transform3D pose
            = boat_water_pose(water, time, middle, a->heading, b->look.length, b->look.beam);
        pose.position.y -= boat_cast_sink(view, b->id);
        // The bow lifts a little with speed, and the boat leans into its turns.
        const float lift = .05f * boat_clamp(a->speed / 9, 0, 1);
        const float lean = boat_clamp(a->turning * a->speed * .018f, -.12f, .12f);
        pose.rotation = boat_pose_euler(
            boat_mat4_mul(boat_mat4_mul(boat_mat4_rotate_z(-lean), boat_mat4_rotate_x(lift)),
                boat_mat4_rotate_xyz(pose.rotation)));
        harbor->boats[slot] = pose;
        trail(a, &b->look, water, time, &frame->traffic);
        // Parked HALV FEM at Saltvika's main wharf: two bollards on the planks and taut tie lines.
        if (!strcmp(b->id, "halv fem") && a->speed < .1f && !far_off(middle, player, 420)) {
            static const BoatColor iron_dark = { 54, 58, 66, 255 };
            static const BoatColor iron_mid = { 74, 78, 86, 255 };
            static const BoatColor brass = { 206, 168, 76, 255 };
            const BoatVec3 posts[2] = { { 20.83f, 1.6f, 63.84f }, { 20.12f, 1.6f, 58.89f } };
            const BoatVec3 ties[2] = { { 20.83f, 2.04f, 63.84f }, { 20.12f, 2.04f, 58.89f } };
            for (int p = 0; p < 2; ++p) {
                boat_figure_part(frame, posts[p], 0, (BoatVec3) { 0, .05f, 0 },
                    (BoatVec3) { .42f, .10f, .42f }, iron_dark, 0);
                boat_figure_part(frame, posts[p], 0, (BoatVec3) { 0, .30f, 0 },
                    (BoatVec3) { .24f, .46f, .24f }, iron_mid, 0);
                boat_figure_part(frame, posts[p], 0, (BoatVec3) { 0, .56f, 0 },
                    (BoatVec3) { .36f, .11f, .36f }, brass, 0);
            }
            const BoatVec3 mid_tie = boat_vec3_lerp(ties[0], ties[1], .5f);
            const BoatVec3 local_q = boat_vec3_transform(
                boat_vec3_sub(mid_tie, pose.position), boat_mat4_rotate_y(-a->heading));
            const float gx = copysignf(b->look.beam * .45f, local_q.x);
            const BoatVec3 cleats[2] = { boat_model_point(pose, (BoatVec3) { gx, .72f, -1.85f }),
                boat_model_point(pose, (BoatVec3) { gx, .64f, 1.85f }) };
            const bool swap
                = boat_vec3_dist_sqr(cleats[0], ties[1]) < boat_vec3_dist_sqr(cleats[0], ties[0]);
            for (int end = 0; end < 2 && harbor->line_count < WATERFRONT_HARBOR_LINES; ++end) {
                const BoatVec3 tie = ties[swap ? 1 - end : end];
                const BoatVec3 delta = boat_vec3_sub(tie, cleats[end]);
                const float length = boat_vec3_len(delta);
                if (length > .05f && length < 20.0f) {
                    harbor->lines[harbor->line_count++]
                        = (Transform3D) { .position = boat_vec3_lerp(cleats[end], tie, .5f),
                              .rotation = { atan2f(-delta.y, delta.z),
                                  atan2f(delta.x, hypotf(delta.y, delta.z)), 0 },
                              .scale = { .055f, .055f, length } };
                }
            }
        }
        if (far_off(middle, player, 600))
            continue;
        const int first = frame->scenery_count;
        boxes(cast, b->boxes, (BoatVec3) { 0 }, BOAT_PI, frame);
        mount(frame, first, pose);
        const BoatVec3 own = { -sinf(a->heading) * a->speed, 0, -cosf(a->heading) * a->speed };
        aboard(view, b->id, pose, time, seen(boat_vec3_sub(player, middle), a->heading),
            seen(boat_vec3_sub(velocity, own), a->heading), frame);
    }
}

void boat_cast_evaluate(const BoatCastView *view, BoatWater water, double time, const Boat *boat,
    WaterfrontSceneFrame *frame)
{
    const BoatVec3 player = { -boat->position.x, boat->height, boat->position.y };
    const BoatVec3 velocity = { -boat->velocity.x, 0, boat->velocity.y };
    const BoatCast *cast = view->cast;
    frame->clearing_count = boat_cast_clearings(view, frame->clearings);
    if (!cast)
        return;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        if (view->greeting_person == i + 1u)
            continue;
        if (boat_cast_here(view, i) && !p->aboard[0] && !far_off(at(&p->spot), player, 600))
            person(cast, p, crossed(view, i), time, player, velocity, frame);
    }
    for (unsigned i = 0; i < cast->thing_count; ++i) {
        const BoatCastThing *t = &cast->things[i];
        if (boat_cast_has(view, i) && !t->aboard[0] && !far_off(at(&t->spot), player, 600))
            boxes(cast, t->boxes, at(&t->spot), turned(&t->spot), frame);
    }
    if (view->sails) {
        const Transform3D hull
            = { .position = { player.x, player.y - boat_cast_sink(view, view->sails), player.z },
                  .rotation = boat_pose_euler(boat_pose_rotation(boat)),
                  .scale = { 1, 1, 1 } };
        // They sit still and look where they are going: the player is right behind them.
        aboard(view, view->sails, hull, time, (BoatVec3) { 0, 0, 1e4f }, (BoatVec3) { 0 }, frame);
    }
    boats(view, water, time, player, velocity, frame);
    for (unsigned i = 0; i < cast->flag_count; ++i) {
        const BoatCastFlag *f = &cast->flags[i];
        BoatVec3 top = at(&f->spot);
        if (!(view->flags >> i & 1) || !f->tall || far_off(top, player, 600))
            continue;
        static const BoatVec3 none = { 0 };
        const BoatVec3 middle = { top.x, top.y + f->tall / 2, top.z };
        boat_figure_part(frame, middle, 0, none, (BoatVec3) { .2f, f->tall, .2f },
            (BoatColor) { 255, 249, 218, 255 }, 0);
        top.y += f->tall;
        boat_figure_part(frame, top, 0, (BoatVec3) { 0, .15f, 0 }, (BoatVec3) { .36f, .3f, .36f },
            (BoatColor) { 244, 190, 62, 255 }, 0);
        top.y -= .1f;
        boat_archipelago_flag(frame, top, f->size, f->colors, i * 7, time);
    }
}

typedef struct {
    int box;
    float strength;
} Lamp;

// The light of a lamp on what is close to it: warm, and the same from all sides.
static void lamplight(WaterfrontSceneFrame *frame, const Lamp *lamps, int count)
{
    static const BoatVec3 warm = { 1, .8f, .56f };
    const BoatVec3 dusk = frame->lighting.unlit;
    for (int i = 0; i < frame->scenery_count; ++i) {
        if (frame->scenery[i].emissive || frame->scenery[i].glows)
            continue;
        const BoatVec3 p = frame->scenery[i].transform.position;
        float most = 0;
        for (int k = 0; k < count; ++k) {
            const Transform3D *lamp = &frame->scenery[lamps[k].box].transform;
            const float reach = 3.2f + 6 * lamp->scale.x;
            const float away = boat_vec3_len(boat_vec3_sub(p, lamp->position));
            most = fmaxf(most, (1 - away / reach) * lamps[k].strength);
        }
        if (most < .06f)
            continue;
        const float lit = .9f * fminf(1, 4 * most) * fminf(1, .3f + most), rest = .45f * (1 - lit);
        BoatColor *c = &frame->scenery[i].color;
        c->r = (unsigned char)((float)c->r * fminf(1, warm.x * lit + dusk.x * rest));
        c->g = (unsigned char)((float)c->g * fminf(1, warm.y * lit + dusk.y * rest));
        c->b = (unsigned char)((float)c->b * fminf(1, warm.z * lit + dusk.z * rest));
        frame->scenery[i].emissive = true;
    }
}

void boat_cast_glow(WaterfrontSceneFrame *frame)
{
    const WaterfrontLighting *light = &frame->lighting;
    Lamp lamps[64];
    int count = 0;
    for (int i = 0; i < frame->scenery_count; ++i) {
        // Not all in the same moment.
        const float dark = .35f + .06f * (float)(i % 6);
        if (!frame->scenery[i].glows)
            continue;
        frame->scenery[i].emissive = light->window_light > dark;
        if (frame->scenery[i].emissive && count < 64)
            lamps[count++] = (Lamp) { i, fminf(1, .2f + (light->window_light - dark) / .15f) };
    }
    if (count)
        lamplight(frame, lamps, count);
}
