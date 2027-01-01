#include "render/boat_figure.h"

#include "core/boat_math.h"
#include "core/boat_pose.h"

#include <math.h>

typedef struct {
    BoatVec3 offset, size;
    BoatColor color;
    float swing;
    bool glows;
} Part;

typedef struct {
    Part list[BOAT_CAST_WORN + 20]; // And the body itself.
    unsigned count;
    BoatVec3 hand;
} Parts;

BoatFigure boat_figure_plain(BoatColor coat)
{
    return (BoatFigure) { .coat = coat,
        .trousers = { 51, 62, 70, 255 },
        .skin = { 186, 153, 117, 255 },
        .wide = 1,
        .tall = 1,
        .size = 1 };
}

BoatFigure boat_figure_of(const BoatCast *cast, const BoatCastPerson *p)
{
    return (BoatFigure) { p->coat, p->trousers, p->skin, p->wide, p->tall, p->size, cast, p };
}

void boat_figure_part(WaterfrontSceneFrame *frame, BoatVec3 origin, float heading, BoatVec3 offset,
    BoatVec3 size, BoatColor color, float swing)
{
    if (frame->scenery_count >= (int)(sizeof(frame->scenery) / sizeof(frame->scenery[0])))
        return;
    offset = boat_vec3_transform(offset, boat_mat4_rotate_y(heading));
    int i = frame->scenery_count++;
    frame->scenery[i].transform = (Transform3D) {
        .position = boat_vec3_add(origin, offset), .rotation = { 0, heading, 0 }, .scale = size
    };
    // Lean first, then turn: the renderers' own order would lean it along the map's Z axis.
    if (swing != 0)
        frame->scenery[i].transform.rotation = boat_pose_euler(
            boat_mat4_mul(boat_mat4_rotate_x(swing), boat_mat4_rotate_y(heading)));
    frame->scenery[i].color = color;
}

static void add(Parts *parts, BoatVec3 offset, BoatVec3 size, BoatColor color, float swing)
{
    if (parts->count < sizeof(parts->list) / sizeof(parts->list[0]))
        parts->list[parts->count++] = (Part) { offset, size, color, swing, false };
}

static void wear(Parts *parts, const BoatCast *cast, BoatCastBoxes boxes, BoatVec3 from)
{
    for (unsigned i = 0; i < boxes.count; ++i) {
        const BoatCastBox *b = &cast->boxes[boxes.first + i];
        BoatVec3 at = boat_vec3_add(from, b->base);
        at.y += b->size.y / 2;
        add(parts, at, b->size, b->color, b->lean);
        parts->list[parts->count - 1].glows = b->glows;
    }
}

static void build(Parts *parts, const BoatFigure *f, BoatFigurePose pose)
{
    const float w = f->wide, t = f->tall;
    parts->count = 0;
    for (int side = -1; side <= 1; side += 2) {
        if (pose.seated) {
            add(parts, (BoatVec3) { side * .15f * w, .72f * t, .17f },
                (BoatVec3) { .2f * w, .2f, .48f }, f->trousers, 0);
            add(parts, (BoatVec3) { side * .15f * w, .54f * t, .36f },
                (BoatVec3) { .2f * w, .46f * t, .24f }, f->trousers, 0);
        } else
            add(parts, (BoatVec3) { side * .15f * w, .4f * t, 0 },
                (BoatVec3) { .2f * w, .75f * t, .24f }, f->trousers, -side * pose.stride);
    }
    add(parts, (BoatVec3) { 0, 1.03f * t, 0 }, (BoatVec3) { .52f * w, .65f * t, .3f * w }, f->coat,
        0);
    for (int side = -1; side <= 1; side += 2) {
        float upper = -.65f * pose.reach - side * pose.stride * .55f * (1 - fminf(1, pose.reach));
        float lower = upper - .18f - .37f * pose.reach;
        if (side > 0 && pose.wave > 0) {
            upper = boat_lerp(upper, -pose.wave, fminf(1, pose.wave));
            lower = upper - .12f;
        }
        BoatVec3 shoulder = { side * .33f * w, 1.29f * t, 0 };
        BoatVec3 elbow = boat_vec3_add(
            shoulder, boat_vec3_transform((BoatVec3) { 0, -.29f, 0 }, boat_mat4_rotate_x(upper)));
        parts->hand = boat_vec3_add(
            elbow, boat_vec3_transform((BoatVec3) { 0, -.27f, 0 }, boat_mat4_rotate_x(lower)));
        add(parts, boat_vec3_lerp(shoulder, elbow, .5f), (BoatVec3) { .16f, .31f, .18f }, f->coat,
            upper);
        add(parts, boat_vec3_lerp(elbow, parts->hand, .5f), (BoatVec3) { .14f, .29f, .16f },
            f->coat, lower);
        add(parts, parts->hand, (BoatVec3) { .13f, .13f, .14f }, f->skin, lower);
    }
    add(parts, (BoatVec3) { 0, 1.56f * t - pose.nod, 0 }, (BoatVec3) { .3f, .34f, .3f }, f->skin,
        0);
    if (f->person) {
        wear(parts, f->cast, f->person->head, (BoatVec3) { 0, 1.56f * t - .17f - pose.nod, 0 });
        wear(parts, f->cast, f->person->body, (BoatVec3) { 0 });
        wear(parts, f->cast, f->person->hand, parts->hand);
    }
}

BoatVec3 boat_figure_draw(WaterfrontSceneFrame *frame, const BoatFigure *figure, BoatVec3 position,
    float heading, BoatFigurePose pose)
{
    Parts parts;
    build(&parts, figure, pose);
    for (unsigned i = 0; i < parts.count; ++i) {
        const Part *p = &parts.list[i];
        boat_figure_part(frame, position, heading, boat_vec3_scale(p->offset, figure->size),
            boat_vec3_scale(p->size, figure->size), p->color, p->swing);
        if (p->glows)
            frame->scenery[frame->scenery_count - 1].glows = true;
    }
    return boat_vec3_add(position,
        boat_vec3_transform(
            boat_vec3_scale(parts.hand, figure->size), boat_mat4_rotate_y(heading)));
}

void boat_figure_portrait(BoatUiCanvas *canvas, const BoatFigure *figure, BoatRect bounds)
{
    const float scale = 44; // Pixels to a metre: an eye is two of them.
    const float middle = bounds.x + bounds.width / 2, chin = 1.56f * figure->tall - .17f;
    const float foot = bounds.y + bounds.height * .62f + chin * scale;
    Parts parts;
    build(&parts, figure, (BoatFigurePose) { 0 });
    bool drawn[sizeof(parts.list) / sizeof(parts.list[0])] = { 0 };
    for (unsigned n = 0; n < parts.count; ++n) {
        unsigned back = parts.count;
        float least = INFINITY;
        for (unsigned i = 0; i < parts.count; ++i) {
            const float front = parts.list[i].offset.z + parts.list[i].size.z / 2;
            if (!drawn[i] && front < least) {
                least = front;
                back = i;
            }
        }
        if (back == parts.count)
            break;
        drawn[back] = true;
        const Part *p = &parts.list[back];
        float x0 = roundf(middle + (p->offset.x - p->size.x / 2) * scale);
        float x1 = roundf(middle + (p->offset.x + p->size.x / 2) * scale);
        float y0 = roundf(foot - (p->offset.y + p->size.y / 2) * scale);
        float y1 = roundf(foot - (p->offset.y - p->size.y / 2) * scale);
        x0 = fmaxf(x0, bounds.x);
        y0 = fmaxf(y0, bounds.y);
        x1 = fminf(x1, bounds.x + bounds.width);
        y1 = fminf(y1, bounds.y + bounds.height);
        if (x1 <= x0 || y1 <= y0)
            continue;
        boat_ui_canvas_fill_rect_i(
            canvas, (int)x0, (int)y0, (int)(x1 - x0), (int)(y1 - y0), p->color);
        if (x1 - x0 > 4 && y1 - y0 > 4) { // The light comes from the left, as on the panel's rows.
            const BoatColor dark = { (unsigned char)(p->color.r * 4 / 5),
                (unsigned char)(p->color.g * 4 / 5), (unsigned char)(p->color.b * 4 / 5), 255 };
            boat_ui_canvas_fill_rect_i(canvas, (int)x1 - 2, (int)y0, 2, (int)(y1 - y0), dark);
        }
    }
}
