#include "render/boat_course_view.h"

BoatColor boat_course_gate_color(const BoatCourse *course, int gate)
{
    if (gate < course->next_gate)
        return (BoatColor) { 86, 157, 150, 255 };
    if (gate == course->next_gate)
        return (BoatColor) { 255, 216, 93, 255 };
    return gate == BOAT_COURSE_GATES - 1 ? (BoatColor) { 245, 245, 245, 255 }
                                         : (BoatColor) { 255, 161, 0, 255 };
}

void boat_course_visit(const BoatCourse *course, BoatCourseBoxDraw draw, void *context)
{
    if (!course->enabled || !course->definition)
        return;
    const BoatColor raywhite = { 245, 245, 245, 255 };
    const BoatColor darkgray = { 80, 80, 80, 255 };
    const BoatCourseGate *gates = course->definition->gates;
    for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
        BoatCourseGate gate = gates[i];
        BoatColor color = boat_course_gate_color(course, i);
        for (int side = -1; side <= 1; side += 2) {
            float x = -(gate.centre.x + side * gate.half_width);
            draw(context,
                (Transform3D) {
                    .position = { x, .6f, gate.centre.y }, .scale = { 1.2f, 1.4f, 1.2f } },
                color);
            draw(context,
                (Transform3D) { .position = { x, 1.6f, gate.centre.y }, .scale = { .2f, 1, .2f } },
                raywhite);
        }
        // Floating dashes mark the crossing span; the finish has a chequered stripe.
        for (float offset = -gate.half_width; offset < gate.half_width; offset += 2) {
            BoatColor stripe = i == BOAT_COURSE_GATES - 1 && ((int)offset % 4 == 0) ? darkgray : color;
            draw(context,
                (Transform3D) {
                    .position = { -(gate.centre.x + offset + .5f), .02f, gate.centre.y },
                    .scale = { 1, .08f, .5f } },
                stripe);
        }
    }
}

static void draw_cpu_box(void *context, Transform3D transform, BoatColor color)
{
    renderer3d_draw_box(context, transform, color);
}

void boat_course_draw(const BoatCourse *course, Renderer3D *renderer)
{
    boat_course_visit(course, draw_cpu_box, renderer);
}
