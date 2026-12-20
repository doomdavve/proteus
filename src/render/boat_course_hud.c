#include "render/boat_course_hud.h"
#include "raylib.h"
#include "render/boat_course_view.h"
#include "render/boat_raylib_types.h"
#include "render/boat_ui.h"

#include <math.h>

void boat_course_hud(const BoatCourse *course, BoatVec2 position, int width)
{
    if (!course->enabled || !course->definition)
        return;
    // Round like the BEST and split readouts (%.2f), so a finish shows the same hundredths.
    int centiseconds = (int)lround(course->elapsed * 100);
    DrawRectangle(8, 8, 224, 62, (Color) { 14, 23, 32, 245 });
    boat_ui_text(TextFormat("S COURSE  %02d:%02d.%02d", centiseconds / 6000,
                     centiseconds / 100 % 60, centiseconds % 100),
        16, 14, 20, RAYWHITE);
    const char *status = course->next_gate == 0  ? "Cross START to begin"
        : course->next_gate == BOAT_COURSE_GATES ? "FINISHED!"
        : course->next_gate == BOAT_COURSE_GATES - 1
        ? "Next: FINISH"
        : TextFormat("Next: buoy gate %d / 2", course->next_gate);
    boat_ui_text(status, 16, 42, 16, (Color) { 255, 216, 93, 255 });
    int left = width - 128;
    if (left < 240)
        return;
    DrawRectangle(left, 8, 120, 148, (Color) { 14, 23, 32, 245 });
    boat_ui_text("S COURSE", left + 8, 14, 12, RAYWHITE);
    const BoatCourseGate *gates = course->definition->gates;
    for (int i = 0; i < BOAT_COURSE_GATES; ++i) {
        BoatCourseGate gate = gates[i];
        int x = left + 60 + (int)gate.centre.x;
        int y = 38 + (int)(gate.centre.y + 60);
        if (i > 0) {
            BoatVec2 last = gates[i - 1].centre;
            DrawLine(left + 60 + (int)last.x, 38 + (int)(last.y + 60), x, y, DARKGRAY);
        }
        Color color = boat_color_to_rl(boat_course_gate_color(course, i));
        DrawLine(x - (int)gate.half_width, y, x + (int)gate.half_width, y, color);
        boat_ui_text(i == 0 ? "S" : i == 3 ? "F" : TextFormat("%d", i), x + 15, y - 4, 10, color);
    }
    int x = left + 60 + (int)fmaxf(-54, fminf(54, position.x));
    int y = 38 + (int)fmaxf(0, fminf(112, position.y + 60));
    DrawCircle(x, y, 3, RAYWHITE);
}
