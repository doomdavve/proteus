#include "render/boat_course_hud.h"

#include "render/boat_course_view.h"

#include <math.h>
#include <stdio.h>

void boat_course_hud_canvas(
    BoatUiCanvas *canvas, const BoatCourse *course, BoatVec2 position, int width)
{
    if (!canvas || !course || !course->enabled || !course->definition)
        return;
    static const BoatColor panel = { 14, 23, 32, 245 };
    static const BoatColor raywhite = { 245, 245, 245, 255 };
    static const BoatColor darkgray = { 80, 80, 80, 255 };
    static const BoatColor gold = { 255, 216, 93, 255 };

    // Round like the BEST and split readouts (%.2f), so a finish shows the same hundredths.
    int centiseconds = (int)lround(course->elapsed * 100);
    boat_ui_canvas_fill_rect_i(canvas, 8, 8, 224, 62, panel);
    char headline[64];
    snprintf(headline, sizeof(headline), "S COURSE  %02d:%02d.%02d", centiseconds / 6000,
        centiseconds / 100 % 60, centiseconds % 100);
    boat_ui_canvas_text(canvas, headline, 16, 14, 20, raywhite);
    char status_buf[64];
    const char *status;
    if (course->next_gate == 0)
        status = "Cross START to begin";
    else if (course->next_gate == BOAT_COURSE_GATES)
        status = "FINISHED!";
    else if (course->next_gate == BOAT_COURSE_GATES - 1)
        status = "Next: FINISH";
    else {
        snprintf(status_buf, sizeof(status_buf), "Next: buoy gate %d / 2", course->next_gate);
        status = status_buf;
    }
    boat_ui_canvas_text(canvas, status, 16, 42, 16, gold);
    int left = width - 128;
    if (left < 240)
        return;
    boat_ui_canvas_fill_rect_i(canvas, left, 8, 120, 148, panel);
    boat_ui_canvas_text(canvas, "S COURSE", left + 8, 14, 12, raywhite);
    const BoatCourseGate *gates = course->definition->gates;
    for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
        BoatCourseGate gate = gates[i];
        int x = left + 60 + (int)gate.centre.x;
        int y = 38 + (int)(gate.centre.y + 60);
        if (i > 0) {
            BoatVec2 last = gates[i - 1].centre;
            boat_ui_canvas_draw_line_i(
                canvas, left + 60 + (int)last.x, 38 + (int)(last.y + 60), x, y, darkgray);
        }
        BoatColor color = boat_course_gate_color(course, i);
        boat_ui_canvas_draw_line_i(
            canvas, x - (int)gate.half_width, y, x + (int)gate.half_width, y, color);
        char label_buf[8];
        const char *gate_label;
        if (i == 0)
            gate_label = "S";
        else if (i == 3)
            gate_label = "F";
        else {
            snprintf(label_buf, sizeof(label_buf), "%d", i);
            gate_label = label_buf;
        }
        boat_ui_canvas_text(canvas, gate_label, x + 15, y - 4, 10, color);
    }
    int x = left + 60 + (int)fmaxf(-54, fminf(54, position.x));
    int y = 38 + (int)fmaxf(0, fminf(112, position.y + 60));
    boat_ui_canvas_fill_circle(canvas, (BoatVec2) { (float)x, (float)y }, 3.0f, raywhite);
}
